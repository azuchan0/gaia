#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GaiaHUD.generated.h"

class AGaiaCreature;
class AGaiaPlant;
class AGaiaPlayerCreature;
class AGaiaPlayerController;

struct FGaiaHudButton
{
	FBox2D Rect;
	FName Id;
};

UCLASS()
class PROJGAIA_API AGaiaHUD : public AHUD
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|HUD")
	float LabelMaxDistance = 7000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|HUD")
	float PopulationSampleInterval = 2.f;

	bool HitTestButton(const FVector2D& ScreenPosition, FName& OutId) const;

protected:
	virtual void DrawHUD() override;

private:
	void DrawTopBar(const AGaiaPlayerController* PC);
	bool DrawButton(FName Id, const FString& Label, float X, float Y, float W, float H, bool bActive, const FLinearColor& Accent);
	void DrawPanel(float X, float Y, float W, float H, const FLinearColor& Accent = FLinearColor(0.3f, 0.8f, 0.4f, 0.8f));
	void DrawBar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label);
	bool ProjectToScreen(const FVector& World, FVector2D& OutScreen) const;
	bool GetScreenBounds(const AActor* Actor, FBox2D& OutBox) const;
	void DrawBrackets(const FBox2D& Box, const FLinearColor& Color, float Thickness);
	void DrawGroundRing(const FVector& Center, float Radius, const FLinearColor& Color);

	void DrawCreatureLabels(const AGaiaPlayerCreature* Player, bool bAuto);
	void DrawWorldMarkers(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player);
	void DrawCursorTooltip(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player);

	void DrawPlayerPanel(const AGaiaPlayerCreature* Player, float X, float Y);
	void DrawMutationChoices(const AGaiaPlayerCreature* Player);
	float DrawTargetCard(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player, AActor* Target, float X, float Y, bool bAuto);
	void DrawHelp();

	float DrawEcosystemPanel(float X, float Y, float W);
	void DrawJournal(float X, float Y, float W, int32 MaxLines);
	void DrawPopulationGraph(float X, float Y, float W, float H);
	void DrawFitnessGraph(float X, float Y, float W, float H);
	void DrawTraitsPanel(float X, float Y, float W);
	void SamplePopulations();

	static FString AbilityLetters(const AGaiaCreature* Creature);
	static FString StateLabel(const AGaiaCreature* Creature);
	static FString FormatTime(float Seconds);
	static FLinearColor SpeciesColor(FName SpeciesId);
	static float ThreatRatio(const AGaiaCreature* Other, const AGaiaPlayerCreature* Player);

	TArray<FGaiaHudButton> Buttons;
	FVector2D MousePosition = FVector2D(-1.f, -1.f);

	TMap<FName, TArray<int32>> PopulationHistory;
	float LastPopulationSample = -1000.f;
	TMap<FName, FVector4> TraitBaseline;
};
