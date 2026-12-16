#include "IslandHUD.h"
#include "IslandStorySubsystem.h"
#include "IslandPlayerController.h"
#include "IslandMapCapture.h"
#include "RegionVolume.h"
#include "QuestTarget.h"
#include "BoatDock.h"
#include "TravellerCharacter.h"
#include "TravellerBoat.h"
#include "TravellerBike.h"
#include "IslandRoad.h"
#include "PrincessCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/TextureRenderTarget2D.h"
#include "CanvasItem.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "IslandHUD"

namespace HudColors
{
	const FLinearColor Body(0.96f, 0.93f, 0.86f, 1.f);
	const FLinearColor Dim(0.78f, 0.75f, 0.68f, 1.f);
	const FLinearColor Gold(0.95f, 0.74f, 0.38f, 1.f);
	const FLinearColor Panel(0.02f, 0.025f, 0.03f, 0.55f);
	const FLinearColor Red(0.95f, 0.32f, 0.25f, 1.f);
	const FLinearColor Ink(0.16f, 0.1f, 0.05f, 1.f);
	const FLinearColor Parchment(0.92f, 0.86f, 0.72f, 0.97f);
	FLinearColor A(const FLinearColor& C, float Alpha) { return FLinearColor(C.R, C.G, C.B, C.A * Alpha); }
}
using namespace HudColors;

// ------------------------------------------------------------------ primitives

UFont* AIslandHUD::MakeFont(int32 Size, const TCHAR* Typeface)
{
	UFont* Base = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	if (!Base)
	{
		return GEngine->GetMediumFont();
	}
	UFont* Font = DuplicateObject<UFont>(Base, this);
	Font->LegacyFontSize = FMath::Max(8, Size);
	Font->LegacyFontName = FName(Typeface);
	return Font;
}

void AIslandHUD::EnsureFonts()
{
	S = FMath::Max(0.5f, Canvas->ClipY / 1080.f);
	if (FMath::IsNearlyEqual(FontScale, S, 0.01f) && FontBody)
	{
		return;
	}
	FontScale = S;
	FontSmall = MakeFont(FMath::RoundToInt(13 * S), TEXT("Regular"));
	FontBody = MakeFont(FMath::RoundToInt(16 * S), TEXT("Regular"));
	FontLarge = MakeFont(FMath::RoundToInt(22 * S), TEXT("Bold"));
	FontBanner = MakeFont(FMath::RoundToInt(34 * S), TEXT("Bold"));
	FontTitle = MakeFont(FMath::RoundToInt(54 * S), TEXT("Bold"));
}

void AIslandHUD::Box(float X, float Y, float W, float H, const FLinearColor& Color)
{
	FCanvasTileItem Tile(FVector2D(X, Y), GWhiteTexture, FVector2D(W, H), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void AIslandHUD::Text(const FString& Str, UFont* Font, float X, float Y, const FLinearColor& Color, bool bCenter, bool bShadow)
{
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Str), Font, Color);
	Item.bCentreX = bCenter;
	if (bShadow)
	{
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f * Color.A), FVector2D(1.5f, 1.5f));
	}
	Canvas->DrawItem(Item);
}

FVector2D AIslandHUD::Measure(const FString& Str, UFont* Font) const
{
	float W = 0.f, H = 0.f;
	Canvas->TextSize(Font, Str, W, H);
	return FVector2D(W, H);
}

TArray<FString> AIslandHUD::Wrap(const FString& Str, UFont* Font, float MaxWidth) const
{
	TArray<FString> Lines;
	TArray<FString> Paragraphs;
	Str.ParseIntoArray(Paragraphs, TEXT("\n"), false);
	for (const FString& Para : Paragraphs)
	{
		TArray<FString> Words;
		Para.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && Measure(Candidate, Font).X > MaxWidth)
			{
				Lines.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Candidate;
			}
		}
		Lines.Add(Line);
	}
	return Lines;
}

float AIslandHUD::WrappedText(const FString& Str, UFont* Font, float X, float Y, float MaxWidth, const FLinearColor& Color, bool bCenter)
{
	const float LineH = Measure(TEXT("Ag"), Font).Y * 1.12f;
	for (const FString& Line : Wrap(Str, Font, MaxWidth))
	{
		Text(Line, Font, X, Y, Color, bCenter, Color.B > 0.4f);
		Y += LineH;
	}
	return Y;
}

void AIslandHUD::Diamond(const FVector2D& Center, float Size, const FLinearColor& Color)
{
	FCanvasTileItem Tile(Center - FVector2D(Size * 0.5f), GWhiteTexture, FVector2D(Size), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Tile.Rotation = FRotator(0.f, 45.f, 0.f);
	Tile.PivotPoint = FVector2D(0.5f, 0.5f);
	Canvas->DrawItem(Tile);
}

void AIslandHUD::BikeIcon(const FVector2D& Center, float Scale)
{
	const float U = S * Scale;
	const FLinearColor Teal(0.45f, 0.9f, 0.85f, 1.f);
	Box(Center.X - 17 * U, Center.Y - 11 * U, 34 * U, 20 * U, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	// wheels
	Diamond(FVector2D(Center.X - 9 * U, Center.Y + 3 * U), 9 * U, Teal);
	Diamond(FVector2D(Center.X + 9 * U, Center.Y + 3 * U), 9 * U, Teal);
	// frame, tank and bars
	Box(Center.X - 9 * U, Center.Y - 3 * U, 18 * U, 3 * U, Teal);
	Box(Center.X - 5 * U, Center.Y - 6 * U, 7 * U, 3 * U, Teal);
	Box(Center.X + 7 * U, Center.Y - 9 * U, 2 * U, 8 * U, Teal);
}

void AIslandHUD::Arrow(const FVector2D& Center, float Size, float YawDegrees, const FLinearColor& Color)
{
	// Map space: up = north (+X), right = east (+Y). Yaw 0 points up.
	const float Rad = FMath::DegreesToRadians(YawDegrees);
	auto Rot = [&](float Fx, float Fy)
	{
		// Fx = forward (up on screen), Fy = right
		const float Sx = Fy * FMath::Cos(Rad) + Fx * FMath::Sin(Rad);
		const float Sy = -(Fx * FMath::Cos(Rad) - Fy * FMath::Sin(Rad));
		return Center + FVector2D(Sx, Sy) * Size;
	};
	FCanvasTriangleItem Tri(Rot(1.f, 0.f), Rot(-0.7f, 0.6f), Rot(-0.7f, -0.6f), GWhiteTexture);
	Tri.SetColor(Color);
	Tri.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tri);
}

// ------------------------------------------------------------------ main draw

void AIslandHUD::DrawHUD()
{
	Super::DrawHUD();
	MenuRects.Reset();
	if (!Canvas)
	{
		return;
	}
	EnsureFonts();

	UIslandStorySubsystem* Story = UIslandStorySubsystem::Get(this);
	AIslandPlayerController* PC = Cast<AIslandPlayerController>(PlayerOwner);
	if (!Story || !PC)
	{
		return;
	}

	const EIslandMenu Menu = PC->GetMenu();
	if (Menu == EIslandMenu::Main || (Menu == EIslandMenu::Settings && !Story->IsStoryRunning()))
	{
		if (Menu == EIslandMenu::Main)
		{
			DrawMainMenu(Story, PC);
		}
		else
		{
			Box(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0, 0, 0, 0.55f));
			Text(LOCTEXT("SettingsTitle", "SETTINGS").ToString(), FontBanner, 120 * S, 160 * S, Gold);
			DrawMenuList(PC, 120 * S, 260 * S, 760 * S, true);
			Text(LOCTEXT("SettingsHelp", "Left/Right or click to change   -   Esc to go back").ToString(), FontSmall, 120 * S, Canvas->ClipY - 80 * S, Dim);
		}
		if (Story->IsNoteOpen())
		{
			DrawNote(Story);
		}
		return;
	}

	if (Story->IsShowingCredits())
	{
		DrawCredits(Story);
		DrawToasts(Story);
		return;
	}

	if (Menu == EIslandMenu::None)
	{
		DrawCompass(Story);
		DrawWorldMarker(Story);
		DrawObjective(Story);
		DrawPrompt(Story);
		DrawSubtitles(Story);
		DrawToasts(Story);
		DrawBanner(Story);
	}
	else if (Menu == EIslandMenu::Map)
	{
		DrawMap(Story);
	}
	else if (Menu == EIslandMenu::Journal)
	{
		DrawJournal(Story, PC);
	}
	else
	{
		DrawPauseMenu(Story, PC);
	}

	if (Story->IsNoteOpen())
	{
		DrawNote(Story);
	}
}

int32 AIslandHUD::HitTestMenu(const FVector2D& Screen) const
{
	for (int32 i = 0; i < MenuRects.Num(); ++i)
	{
		if (MenuRects[i].bIsValid && MenuRects[i].IsInside(Screen))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

// ------------------------------------------------------------------ gameplay HUD

void AIslandHUD::DrawObjective(UIslandStorySubsystem* Story)
{
	const FMissionInfo* Mission = Story->GetCurrentMission();
	const FQuestStep* Step = Story->GetCurrentStep();
	if (!Mission || !Step || !Story->IsStoryRunning())
	{
		return;
	}
	const float X = 48 * S;
	float Y = 44 * S;
	const float W = 470 * S;

	Box(X - 16 * S, Y - 12 * S, 4 * S, 74 * S, A(Gold, 0.9f));
	Text(Mission->Title.ToString().ToUpper(), FontSmall, X, Y, Gold);
	Y += 24 * S;
	Y = WrappedText(Story->GetObjectiveText().ToString(), FontBody, X, Y, W, Body);

	if (Story->IsHintRevealed())
	{
		Y += 6 * S;
		Y = WrappedText(FString(TEXT("Hint: ")) + Step->Hint.ToString(), FontSmall, X, Y, W, Dim);
	}
	else if (Story->IsHintAvailable())
	{
		Y += 6 * S;
		Text(LOCTEXT("HintAvailable", "[H]  Hint available").ToString(), FontSmall, X, Y, A(Gold, 0.85f));
	}

	const float Remaining = Story->GetTimeRemaining();
	if (Remaining >= 0.f)
	{
		const int32 Secs = FMath::CeilToInt(Remaining);
		const FString Clock = FString::Printf(TEXT("%d:%02d"), Secs / 60, Secs % 60);
		const bool bUrgent = Remaining < 30.f;
		const float Pulse = bUrgent ? 0.6f + 0.4f * FMath::Abs(FMath::Sin((float)UIslandStorySubsystem::Now() * 4.f)) : 1.f;
		Text(Clock, FontBanner, Canvas->ClipX * 0.5f, 86 * S, A(bUrgent ? Red : Body, Pulse), true);
	}

	if (const ATravellerBoat* Boat = Cast<ATravellerBoat>(PlayerOwner->GetPawn()))
	{
		Text(LOCTEXT("BoatHelp", "W/S  Row     A/D  Steer     E  Come ashore at a pier").ToString(), FontSmall, X, Canvas->ClipY - 50 * S, Dim);
	}
	else if (const ATravellerBike* Bike = Cast<ATravellerBike>(PlayerOwner->GetPawn()))
	{
		Text(FString::Printf(TEXT("%s     %d km/h"), *LOCTEXT("BikeHelp", "W  Throttle     S  Brake / reverse     A/D  Steer     Shift  Full throttle     E  Get off").ToString(),
			FMath::RoundToInt(FMath::Abs(Bike->GetSpeed()) * 0.036f)), FontSmall, X, Canvas->ClipY - 50 * S, Dim);
	}
}


void AIslandHUD::DrawCompass(UIslandStorySubsystem* Story)
{
	if (!PlayerOwner || !PlayerOwner->PlayerCameraManager)
	{
		return;
	}
	const float CamYaw = PlayerOwner->PlayerCameraManager->GetCameraRotation().Yaw;
	const FVector CamLoc = PlayerOwner->PlayerCameraManager->GetCameraLocation();
	const float CX = Canvas->ClipX * 0.5f;
	const float Y = 30 * S;
	const float HalfW = 330 * S;
	Box(CX - HalfW, Y, HalfW * 2.f, 30 * S, FLinearColor(0, 0, 0, 0.32f));
	Box(CX - 1 * S, Y - 4 * S, 2 * S, 38 * S, A(Gold, 0.8f));

	static const TCHAR* Labels[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
	for (int32 i = 0; i < 8; ++i)
	{
		const float Delta = FMath::FindDeltaAngleDegrees(CamYaw, i * 45.f);
		if (FMath::Abs(Delta) > 90.f)
		{
			continue;
		}
		const float X = CX + Delta / 90.f * HalfW;
		const float Fade = 1.f - FMath::Abs(Delta) / 90.f;
		Text(Labels[i], i % 2 == 0 ? FontBody : FontSmall, X, Y + (i % 2 == 0 ? 4 : 7) * S, A(i == 0 ? Gold : Body, 0.35f + 0.65f * Fade), true);
	}

	FVector Marker;
	if (Story->IsMarkerVisible() && Story->GetMarkerLocation(Marker))
	{
		const float MarkerYaw = (Marker - CamLoc).Rotation().Yaw;
		const float Delta = FMath::Clamp(FMath::FindDeltaAngleDegrees(CamYaw, MarkerYaw), -90.f, 90.f);
		Diamond(FVector2D(CX + Delta / 90.f * HalfW, Y + 15 * S), 11 * S, Gold);
	}
	// The parked motorbike, with its distance, once it is out of sight.
	if (!Cast<ATravellerBike>(PlayerOwner->GetPawn()))
	{
		for (TActorIterator<ATravellerBike> It(GetWorld()); It; ++It)
		{
			const float Dist = FVector::Dist2D(It->GetActorLocation(), CamLoc);
			if (It->GetRider() || Dist < 2500.f)
			{
				break;
			}
			const float BikeYaw = (It->GetActorLocation() - CamLoc).Rotation().Yaw;
			const float Delta = FMath::Clamp(FMath::FindDeltaAngleDegrees(CamYaw, BikeYaw), -90.f, 90.f);
			const float BX = CX + Delta / 90.f * HalfW;
			BikeIcon(FVector2D(BX, Y + 15 * S), 0.75f);
			Text(FString::Printf(TEXT("%d m"), FMath::RoundToInt(Dist / 100.f)), FontSmall, BX, Y + 32 * S, FLinearColor(0.45f, 0.9f, 0.85f, 0.9f), true);
			break;
		}
	}
}

void AIslandHUD::DrawWorldMarker(UIslandStorySubsystem* Story)
{
	FVector Marker;
	if (!Story->IsMarkerVisible() || !Story->GetMarkerLocation(Marker) || !PlayerOwner->PlayerCameraManager)
	{
		return;
	}
	const FVector CamLoc = PlayerOwner->PlayerCameraManager->GetCameraLocation();
	const FVector CamDir = PlayerOwner->PlayerCameraManager->GetCameraRotation().Vector();
	const FVector World = Marker + FVector(0.f, 0.f, 180.f);
	if (FVector::DotProduct(World - CamLoc, CamDir) <= 0.f)
	{
		return;
	}
	const FVector Screen = Project(World, false);
	const float Dist = FVector::Dist(CamLoc, Marker) / 100.f;
	const float Alpha = FMath::Clamp((Dist - 3.f) / 6.f, 0.f, 1.f);
	if (Alpha <= 0.f)
	{
		return;
	}
	Diamond(FVector2D(Screen.X, Screen.Y), 12 * S, A(Gold, Alpha));
	Text(FString::Printf(TEXT("%d m"), FMath::RoundToInt(Dist)), FontSmall, Screen.X, Screen.Y + 12 * S, A(Body, Alpha), true);
}

void AIslandHUD::DrawPrompt(UIslandStorySubsystem* Story)
{
	const ATravellerCharacter* Traveller = Cast<ATravellerCharacter>(PlayerOwner->GetPawn());
	if (!Traveller || !Traveller->GetFocusedInteractable())
	{
		return;
	}
	const FString Prompt = Traveller->GetFocusPrompt().ToString();
	const FVector2D Size = Measure(Prompt, FontBody);
	const float KeyW = 30 * S;
	const float Total = KeyW + 12 * S + Size.X;
	const float X = Canvas->ClipX * 0.5f - Total * 0.5f;
	const float Y = Canvas->ClipY * 0.70f;
	Box(X - 14 * S, Y - 10 * S, Total + 28 * S, Size.Y + 20 * S, Panel);
	Box(X, Y - 3 * S, KeyW, Size.Y + 6 * S, A(Body, 0.92f));
	Text(TEXT("E"), FontBody, X + KeyW * 0.5f, Y, Ink, true, false);
	Text(Prompt, FontBody, X + KeyW + 12 * S, Y, Body);
}

void AIslandHUD::DrawSubtitles(UIslandStorySubsystem* Story)
{
	const FDialogueLine* Line = Story->GetCurrentLine();
	if (!Line)
	{
		return;
	}
	const float MaxW = 980 * S;
	const FString Speaker = Line->Speaker.ToString();
	const TArray<FString> Lines = Wrap(Line->Text.ToString(), FontBody, MaxW);
	const float LineH = Measure(TEXT("Ag"), FontBody).Y * 1.15f;
	const float BlockH = LineH * (Lines.Num() + 1) + 20 * S;
	float Y = Canvas->ClipY - 70 * S - BlockH;
	const float Alpha = FMath::Clamp(Story->GetLineElapsed() / 0.25f, 0.f, 1.f);
	Box(Canvas->ClipX * 0.5f - MaxW * 0.5f - 24 * S, Y - 10 * S, MaxW + 48 * S, BlockH, FLinearColor(0, 0, 0, 0.42f * Alpha));
	Text(Speaker.ToUpper(), FontSmall, Canvas->ClipX * 0.5f, Y, A(Gold, Alpha), true);
	Y += LineH;
	for (const FString& L : Lines)
	{
		Text(L, FontBody, Canvas->ClipX * 0.5f, Y, A(Body, Alpha), true);
		Y += LineH;
	}
}

void AIslandHUD::DrawToasts(UIslandStorySubsystem* Story)
{
	const double Now = UIslandStorySubsystem::Now();
	float Y = Canvas->ClipY * 0.42f;
	for (const FIslandToast& Toast : Story->GetToasts())
	{
		const float Age = (float)(Now - Toast.Time);
		const float Alpha = FMath::Clamp(Age / 0.3f, 0.f, 1.f) * FMath::Clamp((5.f - Age) / 0.8f, 0.f, 1.f);
		const TArray<FString> Lines = Wrap(Toast.Text.ToString(), FontBody, 420 * S);
		const float LineH = Measure(TEXT("Ag"), FontBody).Y * 1.1f;
		const float H = LineH * Lines.Num() + 16 * S;
		Box(32 * S, Y, 460 * S, H, FLinearColor(0, 0, 0, 0.5f * Alpha));
		Box(32 * S, Y, 3 * S, H, A(Gold, Alpha));
		float LY = Y + 8 * S;
		for (const FString& L : Lines)
		{
			Text(L, FontBody, 48 * S, LY, A(Body, Alpha));
			LY += LineH;
		}
		Y += H + 8 * S;
	}
}

void AIslandHUD::DrawBanner(UIslandStorySubsystem* Story)
{
	float Alpha = 0.f;
	const FIslandBanner* Banner = Story->GetActiveBanner(Alpha);
	if (!Banner || Alpha <= 0.f)
	{
		return;
	}
	const float CX = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY * 0.24f;
	if (!Banner->Title.IsEmpty())
	{
		Text(Banner->Title.ToString().ToUpper(), FontBanner, CX, Y, A(Gold, Alpha), true);
		Y += Measure(TEXT("Ag"), FontBanner).Y + 6 * S;
		Box(CX - 180 * S, Y, 360 * S, 2 * S, A(Gold, 0.7f * Alpha));
		Y += 12 * S;
	}
	if (!Banner->Sub.IsEmpty())
	{
		WrappedText(Banner->Sub.ToString(), FontLarge, CX, Y, 900 * S, A(Body, Alpha), true);
	}
}

void AIslandHUD::DrawNote(UIslandStorySubsystem* Story)
{
	const FNoteData* Note = Story->GetOpenNote();
	if (!Note)
	{
		return;
	}
	Box(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0, 0, 0, 0.55f));
	const float W = 760 * S;
	const float Pad = 48 * S;
	const TArray<FString> Lines = Wrap(Note->Text.ToString(), FontBody, W - Pad * 2.f);
	const float LineH = Measure(TEXT("Ag"), FontBody).Y * 1.25f;
	const float H = Pad * 2.f + 60 * S + LineH * Lines.Num() + 40 * S;
	const float X = Canvas->ClipX * 0.5f - W * 0.5f;
	float Y = Canvas->ClipY * 0.5f - H * 0.5f;
	Box(X + 8 * S, Y + 10 * S, W, H, FLinearColor(0, 0, 0, 0.4f));
	Box(X, Y, W, H, Parchment);
	Box(X + 14 * S, Y + 14 * S, W - 28 * S, 2 * S, FLinearColor(0.55f, 0.4f, 0.2f, 0.5f));
	Box(X + 14 * S, Y + H - 16 * S, W - 28 * S, 2 * S, FLinearColor(0.55f, 0.4f, 0.2f, 0.5f));
	Y += Pad;
	Text(Note->Title.ToString(), FontLarge, Canvas->ClipX * 0.5f, Y, Ink, true, false);
	Y += 60 * S;
	for (const FString& L : Lines)
	{
		Text(L, FontBody, X + Pad, Y, Ink, false, false);
		Y += LineH;
	}
	Text(LOCTEXT("CloseNote", "[E]  Close").ToString(), FontSmall, Canvas->ClipX * 0.5f, Y + 14 * S, FLinearColor(0.35f, 0.25f, 0.15f), true, false);
}

// ------------------------------------------------------------------ map & journal

void AIslandHUD::DrawMap(UIslandStorySubsystem* Story)
{
	Box(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0.02f, 0.02f, 0.02f, 0.88f));
	AIslandMapCapture* Capture = nullptr;
	for (TActorIterator<AIslandMapCapture> It(GetWorld()); It; ++It)
	{
		Capture = *It;
		break;
	}
	const float Size = Canvas->ClipY * 0.86f;
	const float MX = Canvas->ClipX * 0.5f - Size * 0.5f;
	const float MY = Canvas->ClipY * 0.5f - Size * 0.5f;
	auto ToScreen = [&](const FVector& World)
	{
		const FVector2D UV = Capture ? Capture->WorldToMap(World) : FVector2D(0.5f, 0.5f);
		return FVector2D(MX + UV.X * Size, MY + UV.Y * Size);
	};

	Box(MX - 10 * S, MY - 10 * S, Size + 20 * S, Size + 20 * S, FLinearColor(0.55f, 0.43f, 0.26f, 1.f));
	UTextureRenderTarget2D* Texture = Capture ? Capture->GetMapTexture() : nullptr;
	if (Texture && Texture->GetResource())
	{
		FCanvasTileItem Tile(FVector2D(MX, MY), Texture->GetResource(), FVector2D(Size, Size), FLinearColor(1.f, 0.92f, 0.76f, 1.f));
		Tile.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Tile);
	}
	else
	{
		Box(MX, MY, Size, Size, FLinearColor(0.12f, 0.2f, 0.24f, 1.f));
		Text(LOCTEXT("Charting", "Charting the island...").ToString(), FontLarge, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f, Body, true);
	}

	if (Capture)
	{
		const bool bRoyalMap = Story->HasItem(TEXT("RoyalMap"));
		// Fog of war over undiscovered regions.
		for (const TWeakObjectPtr<ARegionVolume>& Weak : Story->GetRegions())
		{
			const ARegionVolume* Region = Weak.Get();
			if (!Region)
			{
				continue;
			}
			FVector2D Min, Max;
			Region->GetRect2D(Min, Max);
			const FVector2D A0 = ToScreen(FVector(Max.X, Min.Y, 0));
			const FVector2D A1 = ToScreen(FVector(Min.X, Max.Y, 0));
			const bool bDiscovered = Story->IsRegionDiscovered(Region->RegionId);
			if (!bDiscovered)
			{
				Box(A0.X, A0.Y, A1.X - A0.X, A1.Y - A0.Y, FLinearColor(0.04f, 0.035f, 0.03f, bRoyalMap ? 0.55f : 0.82f));
			}
			if (bDiscovered || bRoyalMap)
			{
				const FVector2D C = (A0 + A1) * 0.5f;
				Text(Story->GetRegionName(Region->RegionId).ToString().ToUpper(), FontSmall, C.X, C.Y, A(Body, bDiscovered ? 0.95f : 0.55f), true);
			}
		}
		// Roads
		for (TActorIterator<AIslandRoad> It(GetWorld()); It; ++It)
		{
			const TArray<FVector>& Pts = It->Points;
			for (int32 k = 3; k < Pts.Num(); k += 3)
			{
				FCanvasLineItem Line(ToScreen(Pts[k - 3]), ToScreen(Pts[k]));
				Line.LineThickness = 3.f * S;
				Line.SetColor(FLinearColor(0.86f, 0.7f, 0.45f, 0.9f));
				Canvas->DrawItem(Line);
			}
			if (Pts.Num() > 1)
			{
				FCanvasLineItem Line(ToScreen(Pts[(Pts.Num() - 1) / 3 * 3]), ToScreen(Pts.Last()));
				Line.LineThickness = 3.f * S;
				Line.SetColor(FLinearColor(0.86f, 0.7f, 0.45f, 0.9f));
				Canvas->DrawItem(Line);
			}
		}
		// Piers
		for (TActorIterator<ABoatDock> It(GetWorld()); It; ++It)
		{
			const FVector2D P = ToScreen(It->GetActorLocation());
			Box(P.X - 5 * S, P.Y - 5 * S, 10 * S, 10 * S, FLinearColor(0.2f, 0.45f, 0.75f, 1.f));
			Text(It->DisplayName.IsEmpty() ? TEXT("Pier") : It->DisplayName.ToString(), FontSmall, P.X, P.Y + 6 * S, Body, true);
		}
		// The motorbike, when nobody is riding it.
		for (TActorIterator<ATravellerBike> It(GetWorld()); It; ++It)
		{
			if (!It->GetRider())
			{
				const FVector2D P = ToScreen(It->GetActorLocation());
				BikeIcon(P, 1.f);
				Text(LOCTEXT("MapBike", "Motorbike").ToString(), FontSmall, P.X, P.Y + 10 * S, FLinearColor(0.45f, 0.9f, 0.85f, 1.f), true);
			}
		}
		// Royal Map sketches: the landmarks and the cabin.
		if (bRoyalMap)
		{
			for (TActorIterator<AQuestTarget> It(GetWorld()); It; ++It)
			{
				if (It->QuestId == TEXT("Landmark"))
				{
					const FVector2D P = ToScreen(It->GetActorLocation() + FVector(1800.f, -1300.f, 0.f));
					Text(TEXT("X"), FontLarge, P.X, P.Y - 12 * S, FLinearColor(0.6f, 0.08f, 0.05f, 1.f), true);
				}
			}
			for (TActorIterator<APrincessCharacter> It(GetWorld()); It; ++It)
			{
				const FVector2D P = ToScreen(It->GetActorLocation());
				Text(TEXT("?"), FontBanner, P.X, P.Y - 22 * S, FLinearColor(0.6f, 0.08f, 0.05f, 1.f), true);
			}
		}
		// Objective
		FVector Marker;
		if (Story->IsMarkerVisible() && Story->GetMarkerLocation(Marker))
		{
			Diamond(ToScreen(Marker), 14 * S, Gold);
		}
		// Player
		if (const APawn* Pawn = PlayerOwner->GetPawn())
		{
			Arrow(ToScreen(Pawn->GetActorLocation()), 12 * S, Pawn->GetActorRotation().Yaw, FLinearColor(0.95f, 0.2f, 0.15f, 1.f));
		}
	}

	Text(LOCTEXT("MapTitle", "HOLLOWMERE").ToString(), FontBanner, Canvas->ClipX * 0.5f, MY - 60 * S, Gold, true);
	Text(LOCTEXT("MapHelp", "[M]  Close        [B]  Call the motorbike").ToString(), FontSmall, Canvas->ClipX * 0.5f, MY + Size + 18 * S, Dim, true);
}

void AIslandHUD::DrawJournal(UIslandStorySubsystem* Story, AIslandPlayerController* PC)
{
	Box(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0.02f, 0.02f, 0.02f, 0.86f));
	const float L = 120 * S;
	float Y = 110 * S;
	Text(LOCTEXT("JournalTitle", "JOURNAL").ToString(), FontBanner, L, Y, Gold);
	Y += 80 * S;

	// Missions
	Text(LOCTEXT("Missions", "STORY").ToString(), FontSmall, L, Y, Dim);
	Y += 30 * S;
	const int32 Current = Story->GetCurrentMissionIndex();
	for (int32 i = 0; i < Story->GetNumMissions(); ++i)
	{
		const FMissionInfo* M = Story->GetMission(i);
		FString Label;
		FLinearColor Color = Body;
		if (i < Current) { Label = FString(TEXT("+  ")) + M->Title.ToString(); Color = Dim; }
		else if (i == Current) { Label = FString(TEXT(">  ")) + M->Title.ToString(); Color = Gold; }
		else { Label = TEXT("   ? ? ?"); Color = A(Dim, 0.5f); }
		Text(Label, FontBody, L, Y, Color);
		Y += 30 * S;
	}
	Y += 20 * S;
	Y = WrappedText(Story->GetObjectiveText().ToString(), FontBody, L, Y, 520 * S, Body);
	Y += 16 * S;
	Text(FString::Printf(TEXT("Lost pages: %d / %d     Time played: %d min"), Story->GetLostPagesFound(), UIslandStorySubsystem::TotalLostPages, FMath::FloorToInt(Story->GetPlayTime() / 60.f)), FontSmall, L, Y, Dim);

	// Notes list on the right
	const float RX = Canvas->ClipX * 0.55f;
	Text(LOCTEXT("Notes", "NOTES & LETTERS").ToString(), FontSmall, RX, 190 * S, Dim);
	DrawMenuList(PC, RX, 225 * S, 560 * S, false);
	Text(LOCTEXT("JournalHelp", "Select a note to read it   -   [J] Close").ToString(), FontSmall, RX, Canvas->ClipY - 80 * S, Dim);
}

// ------------------------------------------------------------------ menus

void AIslandHUD::DrawMenuList(AIslandPlayerController* PC, float X, float Y, float Width, bool bShowValues)
{
	const TArray<FIslandMenuItem> Items = PC->BuildMenuItems();
	const float RowH = 44 * S;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FIslandMenuItem& Item = Items[i];
		const bool bSelected = i == PC->GetSelection() && Item.bEnabled;
		const FBox2D Rect(FVector2D(X - 16 * S, Y), FVector2D(X + Width, Y + RowH - 6 * S));
		MenuRects.Add(Item.bEnabled ? Rect : FBox2D(ForceInit));
		if (bSelected)
		{
			Box(Rect.Min.X, Rect.Min.Y, Rect.Max.X - Rect.Min.X, Rect.Max.Y - Rect.Min.Y, FLinearColor(0.95f, 0.74f, 0.38f, 0.16f));
			Box(Rect.Min.X, Rect.Min.Y, 3 * S, Rect.Max.Y - Rect.Min.Y, Gold);
		}
		const FLinearColor Color = !Item.bEnabled ? A(Dim, 0.4f) : (bSelected ? Gold : Body);
		Text(Item.Label.ToString(), FontLarge, X, Y + 6 * S, Color);
		if (bShowValues && !Item.Value.IsEmpty())
		{
			const FString Value = FString::Printf(TEXT("<  %s  >"), *Item.Value.ToString());
			const FVector2D VS = Measure(Value, FontBody);
			Text(Value, FontBody, X + Width - VS.X - 12 * S, Y + 10 * S, Color);
		}
		Y += RowH;
	}
}

void AIslandHUD::DrawMainMenu(UIslandStorySubsystem* Story, AIslandPlayerController* PC)
{
	// Soft dark gradient on the left so the title reads over the scenery.
	const int32 Bands = 24;
	for (int32 i = 0; i < Bands; ++i)
	{
		const float T = (float)i / Bands;
		Box(Canvas->ClipX * 0.6f * T, 0, Canvas->ClipX * 0.6f / Bands + 1, Canvas->ClipY, FLinearColor(0, 0, 0, 0.72f * (1.f - T)));
	}
	const float X = 120 * S;
	float Y = Canvas->ClipY * 0.22f;
	Text(Story->GameTitle.ToString().ToUpper(), FontTitle, X, Y, Gold);
	Y += Measure(TEXT("Ag"), FontTitle).Y + 4 * S;
	Text(Story->GameSubtitle.ToString(), FontLarge, X + 4 * S, Y, Body);
	Y += 90 * S;
	DrawMenuList(PC, X, Y, 420 * S, false);
	Text(LOCTEXT("MenuHelp", "W/S or mouse to choose   -   Enter / E / click to select").ToString(), FontSmall, X, Canvas->ClipY - 70 * S, Dim);
}

void AIslandHUD::DrawPauseMenu(UIslandStorySubsystem* Story, AIslandPlayerController* PC)
{
	Box(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0, 0, 0, 0.6f));
	const bool bSettings = PC->GetMenu() == EIslandMenu::Settings;
	const float X = 120 * S;
	Text(bSettings ? LOCTEXT("Settings", "SETTINGS").ToString() : LOCTEXT("Paused", "PAUSED").ToString(), FontBanner, X, 160 * S, Gold);
	if (!bSettings)
	{
		if (const FMissionInfo* Mission = Story->GetCurrentMission())
		{
			Text(Mission->Title.ToString(), FontBody, X, 215 * S, Dim);
		}
	}
	DrawMenuList(PC, X, 270 * S, bSettings ? 760 * S : 420 * S, bSettings);
	if (bSettings)
	{
		Text(LOCTEXT("SettingsHelp2", "Left/Right or click to change   -   Esc to go back").ToString(), FontSmall, X, Canvas->ClipY - 80 * S, Dim);
	}
}

void AIslandHUD::DrawCredits(UIslandStorySubsystem* Story)
{
	const float T = (float)Story->GetCreditsElapsed();
	const float Alpha = FMath::Clamp(T / 2.f, 0.f, 1.f);
	Box(0, 0, Canvas->ClipX, Canvas->ClipY, FLinearColor(0, 0, 0, 0.65f * Alpha));
	const float LineH = 46 * S;
	float Y = Canvas->ClipY + 40 * S - T * 55.f * S;
	for (int32 i = 0; i < Story->Credits.Num(); ++i)
	{
		const FString& Line = Story->Credits[i];
		const bool bHeading = i == 0;
		const bool bLabel = i + 1 < Story->Credits.Num() && !Line.IsEmpty() && i > 0 && Story->Credits[i - 1].IsEmpty();
		if (Y > -LineH && Y < Canvas->ClipY + LineH)
		{
			Text(Line, bHeading ? FontTitle : (bLabel ? FontSmall : FontLarge), Canvas->ClipX * 0.5f, Y, A(bHeading || bLabel ? Gold : Body, Alpha), true);
		}
		Y += bHeading ? LineH * 2.f : LineH;
	}
	if (T > 3.f)
	{
		Text(LOCTEXT("Skip", "[E]  Skip").ToString(), FontSmall, Canvas->ClipX - 120 * S, Canvas->ClipY - 60 * S, Dim, true);
	}
}

#undef LOCTEXT_NAMESPACE
