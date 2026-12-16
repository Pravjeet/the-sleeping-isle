#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "IslandHUD.generated.h"

class UFont;
class UIslandStorySubsystem;
class AIslandPlayerController;

/** All in-game UI, drawn on the canvas (no widget assets needed). */
UCLASS()
class PCGCABIN_API AIslandHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	int32 HitTestMenu(const FVector2D& Screen) const;

private:
	void EnsureFonts();
	UFont* MakeFont(int32 Size, const TCHAR* Typeface);

	// primitives
	void Box(float X, float Y, float W, float H, const FLinearColor& Color);
	void Text(const FString& Str, UFont* Font, float X, float Y, const FLinearColor& Color, bool bCenter = false, bool bShadow = true);
	FVector2D Measure(const FString& Str, UFont* Font) const;
	TArray<FString> Wrap(const FString& Str, UFont* Font, float MaxWidth) const;
	float WrappedText(const FString& Str, UFont* Font, float X, float Y, float MaxWidth, const FLinearColor& Color, bool bCenter = false);
	void Diamond(const FVector2D& Center, float Size, const FLinearColor& Color);
	void Arrow(const FVector2D& Center, float Size, float YawDegrees, const FLinearColor& Color);
	/** A small motorbike glyph (two wheels and a frame) for the map and compass. */
	void BikeIcon(const FVector2D& Center, float Scale);

	// sections
	void DrawObjective(UIslandStorySubsystem* Story);
	void DrawCompass(UIslandStorySubsystem* Story);
	void DrawWorldMarker(UIslandStorySubsystem* Story);
	void DrawPrompt(UIslandStorySubsystem* Story);
	void DrawSubtitles(UIslandStorySubsystem* Story);
	void DrawToasts(UIslandStorySubsystem* Story);
	void DrawBanner(UIslandStorySubsystem* Story);
	void DrawNote(UIslandStorySubsystem* Story);
	void DrawMap(UIslandStorySubsystem* Story);
	void DrawJournal(UIslandStorySubsystem* Story, AIslandPlayerController* PC);
	void DrawMainMenu(UIslandStorySubsystem* Story, AIslandPlayerController* PC);
	void DrawMenuList(AIslandPlayerController* PC, float X, float Y, float Width, bool bShowValues);
	void DrawPauseMenu(UIslandStorySubsystem* Story, AIslandPlayerController* PC);
	void DrawCredits(UIslandStorySubsystem* Story);

	UPROPERTY(Transient) TObjectPtr<UFont> FontSmall;
	UPROPERTY(Transient) TObjectPtr<UFont> FontBody;
	UPROPERTY(Transient) TObjectPtr<UFont> FontLarge;
	UPROPERTY(Transient) TObjectPtr<UFont> FontBanner;
	UPROPERTY(Transient) TObjectPtr<UFont> FontTitle;
	float FontScale = 0.f;
	float S = 1.f;
	TArray<FBox2D> MenuRects;
};
