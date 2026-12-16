#include "IslandPlayerController.h"
#include "IslandStorySubsystem.h"
#include "IslandHUD.h"
#include "TravellerCharacter.h"
#include "TravellerBoat.h"
#include "TravellerBike.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Camera/CameraActor.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "IslandPC"

namespace
{
	const int32 FrameLimits[] = { 0, 30, 60, 90, 120, 144 };
	FText QualityName(int32 Level)
	{
		switch (Level)
		{
		case 0: return LOCTEXT("Low", "Low");
		case 1: return LOCTEXT("Medium", "Medium");
		case 2: return LOCTEXT("High", "High");
		case 3: return LOCTEXT("Epic", "Epic");
		case 4: return LOCTEXT("Cinematic", "Cinematic");
		default: return LOCTEXT("Custom", "Custom");
		}
	}
	FText OnOff(bool b) { return b ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); }
}

AIslandPlayerController::AIslandPlayerController()
{
	bShowMouseCursor = false;
}

UInputAction* AIslandPlayerController::MakeAction(EInputActionValueType Type, bool bWhenPaused)
{
	UInputAction* Action = NewObject<UInputAction>(this);
	Action->ValueType = Type;
	Action->bTriggerWhenPaused = bWhenPaused;
	return Action;
}

void AIslandPlayerController::MapKey(UInputAction* Action, FKey Key, bool bSwizzle, bool bNegate, bool bNegateY)
{
	FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
	if (bSwizzle)
	{
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(this);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
	}
	if (bNegate)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}
	if (bNegateY)
	{
		UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(this);
		Negate->bX = false;
		Negate->bY = true;
		Negate->bZ = false;
		Mapping.Modifiers.Add(Negate);
	}
}

void AIslandPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!Context)
	{
		Context = NewObject<UInputMappingContext>(this);
		MoveAction = MakeAction(EInputActionValueType::Axis2D, false);
		LookAction = MakeAction(EInputActionValueType::Axis2D, false);
		LookStickAction = MakeAction(EInputActionValueType::Axis2D, false);
		JumpAction = MakeAction(EInputActionValueType::Boolean, false);
		SprintAction = MakeAction(EInputActionValueType::Boolean, false);
		InteractAction = MakeAction(EInputActionValueType::Boolean, true);
		MapAction = MakeAction(EInputActionValueType::Boolean, true);
		JournalAction = MakeAction(EInputActionValueType::Boolean, true);
		HintAction = MakeAction(EInputActionValueType::Boolean, false);
		BackAction = MakeAction(EInputActionValueType::Boolean, true);
		UpAction = MakeAction(EInputActionValueType::Boolean, true);
		DownAction = MakeAction(EInputActionValueType::Boolean, true);
		LeftAction = MakeAction(EInputActionValueType::Boolean, true);
		RightAction = MakeAction(EInputActionValueType::Boolean, true);
		AcceptAction = MakeAction(EInputActionValueType::Boolean, true);
		ClickAction = MakeAction(EInputActionValueType::Boolean, true);
		CallBikeAction = MakeAction(EInputActionValueType::Boolean, true);

		MapKey(MoveAction, EKeys::W, true);
		MapKey(MoveAction, EKeys::S, true, true);
		MapKey(MoveAction, EKeys::D);
		MapKey(MoveAction, EKeys::A, false, true);
		MapKey(MoveAction, EKeys::Gamepad_Left2D);
		MapKey(LookAction, EKeys::Mouse2D);
		MapKey(LookStickAction, EKeys::Gamepad_Right2D);
		MapKey(JumpAction, EKeys::SpaceBar);
		MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
		MapKey(SprintAction, EKeys::LeftShift);
		MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
		MapKey(InteractAction, EKeys::E);
		MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);
		MapKey(MapAction, EKeys::M);
		MapKey(MapAction, EKeys::Gamepad_Special_Left);
		MapKey(JournalAction, EKeys::J);
		MapKey(JournalAction, EKeys::Tab);
		MapKey(JournalAction, EKeys::Gamepad_FaceButton_Top);
		MapKey(HintAction, EKeys::H);
		MapKey(HintAction, EKeys::Gamepad_DPad_Up);
		MapKey(CallBikeAction, EKeys::B);
		MapKey(CallBikeAction, EKeys::Gamepad_DPad_Down);
		MapKey(BackAction, EKeys::Escape);
		MapKey(BackAction, EKeys::P);
		MapKey(BackAction, EKeys::Gamepad_Special_Right);
		MapKey(BackAction, EKeys::Gamepad_FaceButton_Right);
		MapKey(UpAction, EKeys::Up);
		MapKey(UpAction, EKeys::W);
		MapKey(UpAction, EKeys::Gamepad_DPad_Up);
		MapKey(DownAction, EKeys::Down);
		MapKey(DownAction, EKeys::S);
		MapKey(DownAction, EKeys::Gamepad_DPad_Down);
		MapKey(LeftAction, EKeys::Left);
		MapKey(LeftAction, EKeys::A);
		MapKey(LeftAction, EKeys::Gamepad_DPad_Left);
		MapKey(RightAction, EKeys::Right);
		MapKey(RightAction, EKeys::D);
		MapKey(RightAction, EKeys::Gamepad_DPad_Right);
		MapKey(AcceptAction, EKeys::Enter);
		MapKey(AcceptAction, EKeys::SpaceBar);
		MapKey(AcceptAction, EKeys::Gamepad_FaceButton_Bottom);
		MapKey(ClickAction, EKeys::LeftMouseButton);
	}

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EIC)
	{
		return;
	}
	EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AIslandPlayerController::OnMove);
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &AIslandPlayerController::OnLook);
	EIC->BindAction(LookStickAction, ETriggerEvent::Triggered, this, &AIslandPlayerController::OnLookStick);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnJump);
	EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &AIslandPlayerController::OnJumpEnd);
	EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnSprintStart);
	EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &AIslandPlayerController::OnSprintEnd);
	EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnInteract);
	EIC->BindAction(MapAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnMap);
	EIC->BindAction(CallBikeAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnCallBike);
	EIC->BindAction(JournalAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnJournal);
	EIC->BindAction(HintAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnHint);
	EIC->BindAction(BackAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnBack);
	EIC->BindAction(UpAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnUIUp);
	EIC->BindAction(DownAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnUIDown);
	EIC->BindAction(LeftAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnUILeft);
	EIC->BindAction(RightAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnUIRight);
	EIC->BindAction(AcceptAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnUIAccept);
	EIC->BindAction(ClickAction, ETriggerEvent::Started, this, &AIslandPlayerController::OnClick);
}

void AIslandPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(Context, 0);
	}
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = -75.f;
		PlayerCameraManager->ViewPitchMax = 50.f;
		PlayerCameraManager->StartCameraFade(1.f, 1.f, 10.f, FLinearColor::Black, false, true);
	}
}

void AIslandPlayerController::OnStoryWorldReady()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (Story && Story->ShouldShowMainMenu())
	{
		for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("MenuCamera")))
			{
				SetViewTarget(*It);
				break;
			}
		}
		OpenMenu(EIslandMenu::Main);
	}
	else
	{
		Menu = EIslandMenu::None;
		ApplyInputMode();
	}
	if (PlayerCameraManager)
	{
		PlayerCameraManager->StartCameraFade(1.f, 0.f, 2.5f, FLinearColor::Black, false, false);
	}
}

// ------------------------------------------------------------------ Gameplay input

void AIslandPlayerController::OnMove(const FInputActionValue& Value)
{
	if (IsMenuOpen())
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	if (ATravellerBoat* Boat = Cast<ATravellerBoat>(GetPawn()))
	{
		Boat->MoveInput(Axis);
	}
	else if (ATravellerBike* Bike = Cast<ATravellerBike>(GetPawn()))
	{
		Bike->MoveInput(Axis);
	}
	else if (ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn()))
	{
		Traveller->MoveInput(Axis);
	}
}

void AIslandPlayerController::OnLook(const FInputActionValue& Value)
{
	if (IsMenuOpen())
	{
		return;
	}
	const FVector2D Raw = Value.Get<FVector2D>();
	const FVector2D Axis(Raw.X * MouseSensitivity, -Raw.Y * MouseSensitivity * (bInvertY ? -1.f : 1.f));
	if (ATravellerBike* Bike = Cast<ATravellerBike>(GetPawn()); Bike && !Axis.IsNearlyZero(0.05f))
	{
		Bike->NotifyLook();
	}
	AddYawInput(Axis.X);
	AddPitchInput(Axis.Y);
}

void AIslandPlayerController::OnLookStick(const FInputActionValue& Value)
{
	if (IsMenuOpen())
	{
		return;
	}
	const FVector2D Raw = Value.Get<FVector2D>();
	const float Dt = GetWorld()->GetDeltaSeconds();
	if (ATravellerBike* Bike = Cast<ATravellerBike>(GetPawn()); Bike && !Raw.IsNearlyZero(0.2f))
	{
		Bike->NotifyLook();
	}
	AddYawInput(Raw.X * 70.f * Dt * MouseSensitivity);
	AddPitchInput(-Raw.Y * 50.f * Dt * MouseSensitivity * (bInvertY ? -1.f : 1.f));
}

void AIslandPlayerController::OnJump()
{
	if (IsMenuOpen())
	{
		return;
	}
	if (ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn()))
	{
		Traveller->Jump();
	}
}

void AIslandPlayerController::OnJumpEnd()
{
	if (ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn()))
	{
		Traveller->StopJumping();
	}
}

void AIslandPlayerController::OnSprintStart()
{
	if (ATravellerBike* Bike = Cast<ATravellerBike>(GetPawn()))
	{
		Bike->SetBoost(true);
		return;
	}
	if (ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn()))
	{
		Traveller->SetSprinting(true);
	}
}

void AIslandPlayerController::OnSprintEnd()
{
	if (ATravellerBike* Bike = Cast<ATravellerBike>(GetPawn()))
	{
		Bike->SetBoost(false);
		return;
	}
	if (ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn()))
	{
		Traveller->SetSprinting(false);
	}
}

void AIslandPlayerController::OnInteract()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (!Story)
	{
		return;
	}
	if (Story->IsNoteOpen())
	{
		Story->CloseNote();
		return;
	}
	if (IsMenuOpen())
	{
		OnUIAccept();
		return;
	}
	if (Story->IsShowingCredits() && Story->GetCreditsElapsed() > 3.0)
	{
		Story->SkipCredits();
		return;
	}
	if (ATravellerBoat* Boat = Cast<ATravellerBoat>(GetPawn()))
	{
		Boat->TryDisembark();
		return;
	}
	if (ATravellerBike* Bike = Cast<ATravellerBike>(GetPawn()))
	{
		if (Story->IsDialogueActive())
		{
			Story->AdvanceDialogue();
		}
		else
		{
			Bike->TryDismount();
		}
		return;
	}
	ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn());
	if (Story->IsDialogueActive() && (!Traveller || !Traveller->GetFocusedInteractable()))
	{
		Story->AdvanceDialogue();
		return;
	}
	if (Traveller)
	{
		Traveller->TryInteract();
	}
}

void AIslandPlayerController::OnMap()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (Story && Story->IsNoteOpen())
	{
		return;
	}
	if (Menu == EIslandMenu::Map)
	{
		CloseMenu();
	}
	else if (Menu == EIslandMenu::None)
	{
		OpenMenu(EIslandMenu::Map);
	}
}

void AIslandPlayerController::OnJournal()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (Story && Story->IsNoteOpen())
	{
		return;
	}
	if (Menu == EIslandMenu::Journal)
	{
		CloseMenu();
	}
	else if (Menu == EIslandMenu::None)
	{
		OpenMenu(EIslandMenu::Journal);
	}
}

void AIslandPlayerController::OnHint()
{
	if (UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this))
	{
		Story->RevealHint();
	}
}

void AIslandPlayerController::OnBack()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (Story && Story->IsNoteOpen())
	{
		Story->CloseNote();
		return;
	}
	switch (Menu)
	{
	case EIslandMenu::None:
		OpenMenu(EIslandMenu::Pause);
		break;
	case EIslandMenu::Main:
		break;
	case EIslandMenu::Settings:
		OpenMenu(PreviousMenu == EIslandMenu::Main ? EIslandMenu::Main : EIslandMenu::Pause);
		break;
	default:
		CloseMenu();
		break;
	}
}

// ------------------------------------------------------------------ Menus

void AIslandPlayerController::OpenMenu(EIslandMenu NewMenu)
{
	if (NewMenu == EIslandMenu::Settings)
	{
		PreviousMenu = Menu;
	}
	Menu = NewMenu;
	Selection = 0;
	const TArray<FIslandMenuItem> Items = BuildMenuItems();
	while (Items.IsValidIndex(Selection) && !Items[Selection].bEnabled)
	{
		++Selection;
	}
	if (Menu != EIslandMenu::Main && Menu != EIslandMenu::None && !IsPaused())
	{
		UGameplayStatics::SetGamePaused(this, true);
		bPausedByMenu = true;
	}
	ApplyInputMode();
}

void AIslandPlayerController::CloseMenu()
{
	Menu = EIslandMenu::None;
	if (bPausedByMenu)
	{
		bPausedByMenu = false;
		UGameplayStatics::SetGamePaused(this, false);
	}
	ApplyInputMode();
}

void AIslandPlayerController::ApplyInputMode()
{
	const bool bCursor = Menu == EIslandMenu::Main || Menu == EIslandMenu::Pause || Menu == EIslandMenu::Settings || Menu == EIslandMenu::Journal;
	bShowMouseCursor = bCursor;
	if (bCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

TArray<FIslandMenuItem> AIslandPlayerController::BuildMenuItems() const
{
	TArray<FIslandMenuItem> Items;
	const UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	const bool bHasSave = Story && Story->HasSaveGame();
	auto Add = [&Items](FName Id, FText Label, FText Value = FText::GetEmpty(), bool bEnabled = true)
	{
		FIslandMenuItem Item;
		Item.Id = Id;
		Item.Label = Label;
		Item.Value = Value;
		Item.bEnabled = bEnabled;
		Items.Add(Item);
	};

	switch (Menu)
	{
	case EIslandMenu::Main:
		Add(TEXT("Continue"), LOCTEXT("Continue", "Continue"), FText::GetEmpty(), bHasSave);
		Add(TEXT("NewGame"), LOCTEXT("NewGame", "New Game"));
		Add(TEXT("Settings"), LOCTEXT("Settings", "Settings"));
		Add(TEXT("Quit"), LOCTEXT("Quit", "Quit to Desktop"));
		break;
	case EIslandMenu::Pause:
		Add(TEXT("Resume"), LOCTEXT("Resume", "Resume"));
		Add(TEXT("Map"), LOCTEXT("Map", "Map"));
		Add(TEXT("Journal"), LOCTEXT("Journal", "Journal"));
		Add(TEXT("Settings"), LOCTEXT("Settings", "Settings"));
		Add(TEXT("Retry"), LOCTEXT("Retry", "Restart from Checkpoint"), FText::GetEmpty(), bHasSave);
		Add(TEXT("MainMenu"), LOCTEXT("MainMenu", "Quit to Main Menu"));
		Add(TEXT("Quit"), LOCTEXT("Quit", "Quit to Desktop"));
		break;
	case EIslandMenu::Settings:
	{
		UGameUserSettings* S = UGameUserSettings::GetGameUserSettings();
		float Normalized = 1.f, Value = 100.f, Min = 50.f, Max = 100.f;
		S->GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
		const EWindowMode::Type Mode = S->GetFullscreenMode();
		const FText ModeText = Mode == EWindowMode::Fullscreen ? LOCTEXT("Fullscreen", "Fullscreen")
			: Mode == EWindowMode::WindowedFullscreen ? LOCTEXT("Borderless", "Borderless") : LOCTEXT("Windowed", "Windowed");
		const int32 Limit = FMath::RoundToInt(S->GetFrameRateLimit());
		Add(TEXT("Quality"), LOCTEXT("Quality", "Graphics Quality"), QualityName(S->GetOverallScalabilityLevel()));
		Add(TEXT("ResScale"), LOCTEXT("ResScale", "Resolution Scale"), FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value))));
		Add(TEXT("WindowMode"), LOCTEXT("WindowMode", "Display Mode"), ModeText);
		Add(TEXT("VSync"), LOCTEXT("VSync", "V-Sync"), OnOff(S->IsVSyncEnabled()));
		Add(TEXT("FrameLimit"), LOCTEXT("FrameLimit", "Frame Rate Limit"), Limit <= 0 ? LOCTEXT("Unlimited", "Unlimited") : FText::AsNumber(Limit));
		Add(TEXT("Sensitivity"), LOCTEXT("Sensitivity", "Look Sensitivity"), FText::FromString(FString::Printf(TEXT("%.2f"), MouseSensitivity)));
		Add(TEXT("InvertY"), LOCTEXT("InvertY", "Invert Look Y"), OnOff(bInvertY));
		Add(TEXT("AutoDetect"), LOCTEXT("AutoDetect", "Auto-Detect Best Settings"));
		Add(TEXT("Back"), LOCTEXT("Back", "Back"));
		break;
	}
	case EIslandMenu::Journal:
		if (Story)
		{
			for (const FName& Key : Story->GetReadNotes())
			{
				if (const FNoteData* Note = Story->FindNote(Key))
				{
					Add(Key, Note->Title);
				}
			}
		}
		Add(TEXT("Back"), LOCTEXT("Close", "Close Journal"));
		break;
	default:
		break;
	}
	return Items;
}

void AIslandPlayerController::ActivateItem(int32 Index, int32 Direction)
{
	const TArray<FIslandMenuItem> Items = BuildMenuItems();
	if (!Items.IsValidIndex(Index) || !Items[Index].bEnabled)
	{
		return;
	}
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	const FName Id = Items[Index].Id;
	const int32 Dir = Direction == 0 ? 1 : Direction;

	if (Menu == EIslandMenu::Journal)
	{
		if (Id == TEXT("Back"))
		{
			CloseMenu();
		}
		else if (Story && Direction == 0)
		{
			Story->OpenNote(Id);
		}
		return;
	}

	if (Menu == EIslandMenu::Settings)
	{
		UGameUserSettings* S = UGameUserSettings::GetGameUserSettings();
		if (Id == TEXT("Quality"))
		{
			const int32 Current = FMath::Max(0, S->GetOverallScalabilityLevel());
			S->SetOverallScalabilityLevel((Current + Dir + 5) % 5);
		}
		else if (Id == TEXT("ResScale"))
		{
			float Normalized = 1.f, Value = 100.f, Min = 50.f, Max = 100.f;
			S->GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
			float Next = FMath::RoundToFloat(Value / 5.f) * 5.f + Dir * 5.f;
			if (Next > 100.f) Next = 50.f;
			if (Next < 50.f) Next = 100.f;
			S->SetResolutionScaleValueEx(Next);
		}
		else if (Id == TEXT("WindowMode"))
		{
			const EWindowMode::Type Modes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
			int32 Current = 0;
			for (int32 i = 0; i < 3; ++i) { if (Modes[i] == S->GetFullscreenMode()) { Current = i; } }
			const EWindowMode::Type Next = Modes[(Current + Dir + 3) % 3];
			S->SetFullscreenMode(Next);
			if (Next != EWindowMode::Windowed)
			{
				S->SetScreenResolution(S->GetDesktopResolution());
			}
			else
			{
				S->SetScreenResolution(FIntPoint(1600, 900));
			}
		}
		else if (Id == TEXT("VSync"))
		{
			S->SetVSyncEnabled(!S->IsVSyncEnabled());
		}
		else if (Id == TEXT("FrameLimit"))
		{
			const int32 Count = UE_ARRAY_COUNT(FrameLimits);
			int32 Current = 0;
			for (int32 i = 0; i < Count; ++i) { if (FMath::RoundToInt(S->GetFrameRateLimit()) == FrameLimits[i]) { Current = i; } }
			S->SetFrameRateLimit((float)FrameLimits[(Current + Dir + Count) % Count]);
		}
		else if (Id == TEXT("Sensitivity"))
		{
			MouseSensitivity = MouseSensitivity + Dir * 0.25f;
			if (MouseSensitivity > 3.01f) MouseSensitivity = 0.25f;
			if (MouseSensitivity < 0.24f) MouseSensitivity = 3.f;
			SaveConfig();
		}
		else if (Id == TEXT("InvertY"))
		{
			bInvertY = !bInvertY;
			SaveConfig();
		}
		else if (Id == TEXT("AutoDetect"))
		{
			S->RunHardwareBenchmark();
			S->ApplyHardwareBenchmarkResults();
			if (Story)
			{
				Story->ShowToast(FText::Format(LOCTEXT("Detected", "Recommended quality: {0}"), QualityName(S->GetOverallScalabilityLevel())));
			}
		}
		else if (Id == TEXT("Back"))
		{
			OpenMenu(PreviousMenu == EIslandMenu::Main ? EIslandMenu::Main : EIslandMenu::Pause);
			return;
		}
		S->ApplySettings(false);
		S->SaveSettings();
		return;
	}

	if (Direction != 0)
	{
		return;
	}
	if (Id == TEXT("Continue"))
	{
		CloseMenu();
		if (Story) Story->ContinueGame();
	}
	else if (Id == TEXT("NewGame"))
	{
		CloseMenu();
		if (Story) Story->StartNewGame();
		if (GetPawn())
		{
			SetViewTargetWithBlend(GetPawn(), 3.f, VTBlend_Cubic);
		}
	}
	else if (Id == TEXT("Settings"))
	{
		OpenMenu(EIslandMenu::Settings);
	}
	else if (Id == TEXT("Quit"))
	{
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
	else if (Id == TEXT("Resume"))
	{
		CloseMenu();
	}
	else if (Id == TEXT("Map"))
	{
		CloseMenu();
		OpenMenu(EIslandMenu::Map);
	}
	else if (Id == TEXT("Journal"))
	{
		CloseMenu();
		OpenMenu(EIslandMenu::Journal);
	}
	else if (Id == TEXT("Retry"))
	{
		CloseMenu();
		if (Story) Story->RetryFromCheckpoint();
	}
	else if (Id == TEXT("MainMenu"))
	{
		CloseMenu();
		if (Story) Story->ReturnToMainMenu();
	}
}

void AIslandPlayerController::OnUIUp()
{
	if (!IsMenuOpen())
	{
		return;
	}
	const TArray<FIslandMenuItem> Items = BuildMenuItems();
	for (int32 Step = 0; Step < Items.Num(); ++Step)
	{
		Selection = (Selection - 1 + Items.Num()) % FMath::Max(1, Items.Num());
		if (Items[Selection].bEnabled) break;
	}
}

void AIslandPlayerController::OnUIDown()
{
	if (!IsMenuOpen())
	{
		return;
	}
	const TArray<FIslandMenuItem> Items = BuildMenuItems();
	for (int32 Step = 0; Step < Items.Num(); ++Step)
	{
		Selection = (Selection + 1) % FMath::Max(1, Items.Num());
		if (Items[Selection].bEnabled) break;
	}
}

void AIslandPlayerController::OnUILeft()
{
	if (Menu == EIslandMenu::Settings)
	{
		ActivateItem(Selection, -1);
	}
}

void AIslandPlayerController::OnUIRight()
{
	if (Menu == EIslandMenu::Settings)
	{
		ActivateItem(Selection, 1);
	}
}

void AIslandPlayerController::OnUIAccept()
{
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (Story && Story->IsNoteOpen())
	{
		Story->CloseNote();
		return;
	}
	if (Menu == EIslandMenu::Map)
	{
		CloseMenu();
		return;
	}
	if (IsMenuOpen())
	{
		ActivateItem(Selection, 0);
	}
}

void AIslandPlayerController::OnClick()
{
	if (!IsMenuOpen())
	{
		return;
	}
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	if (Story && Story->IsNoteOpen())
	{
		Story->CloseNote();
		return;
	}
	float X = 0.f, Y = 0.f;
	if (!GetMousePosition(X, Y))
	{
		return;
	}
	if (AIslandHUD* IslandHUD = Cast<AIslandHUD>(GetHUD()))
	{
		const int32 Hit = IslandHUD->HitTestMenu(FVector2D(X, Y));
		if (Hit != INDEX_NONE)
		{
			Selection = Hit;
			ActivateItem(Hit, 0);
		}
	}
}

void AIslandPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!bShowMouseCursor)
	{
		return;
	}
	float X = 0.f, Y = 0.f;
	if (GetMousePosition(X, Y))
	{
		static FVector2D LastMouse = FVector2D::ZeroVector;
		const FVector2D Mouse(X, Y);
		if (!Mouse.Equals(LastMouse, 0.5f))
		{
			LastMouse = Mouse;
			if (AIslandHUD* IslandHUD = Cast<AIslandHUD>(GetHUD()))
			{
				const int32 Hit = IslandHUD->HitTestMenu(Mouse);
				if (Hit != INDEX_NONE)
				{
					Selection = Hit;
				}
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE

void AIslandPlayerController::OnCallBike()
{
	// B (or D-pad down): bring the parked motorbike to where the traveller stands.
	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(GetPawn());   // not while riding (the pawn is the bike then)
	if (Menu != EIslandMenu::None || !Traveller || Traveller->IsInCutscene() || (Story && Story->IsNoteOpen()))
	{
		return;
	}
	for (TActorIterator<ATravellerBike> It(GetWorld()); It; ++It)
	{
		It->SummonTo(Traveller);
		return;
	}
}
