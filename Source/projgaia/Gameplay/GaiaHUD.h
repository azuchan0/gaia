// Projet GAIA - Gameplay : HUD (bandeau, selection, selecteur d'objectif, journal, courbes d'evolution).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GaiaHUD.generated.h"

class AGaiaCreature;
class AGaiaPlant;
class AGaiaPlayerCreature;
class AGaiaPlayerController;

/** Bouton dessine au Canvas : zone cliquable + identifiant transmis au controleur. */
struct FGaiaHudButton
{
	FBox2D Rect;
	FName Id;
};

/**
 * HUD dessine au Canvas (aucun asset UMG requis).
 *  Commun : bandeau du haut (mode Jouer / Auto, vitesse de simulation, temps, aide), surlignage de la cible
 *    survolee, info-bulle au curseur, etiquettes au-dessus des creatures.
 *  Mode Jouer : panneau de la creature, fiche de la cible selectionnee avec le SELECTEUR D'OBJECTIF
 *    (attaquer / suivre / fuir, manger / y aller), trace de l'objectif en cours, cartes de mutation cliquables,
 *    panneau ecosysteme et journal.
 *  Mode Auto : journal detaille, courbes de population et de fitness, evolution des traits moyens par espece,
 *    fiche de la creature filmee.
 * Les boutons sont enregistres a chaque image ; le controleur les interroge au clic (HitTestButton).
 */
UCLASS()
class PROJGAIA_API AGaiaHUD : public AHUD
{
	GENERATED_BODY()

public:
	/** Distance max a laquelle les etiquettes de creatures sont affichees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|HUD")
	float LabelMaxDistance = 7000.f;

	/** Intervalle (temps simule) entre deux mesures des populations. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|HUD")
	float PopulationSampleInterval = 2.f;

	/** Bouton sous la position ecran donnee (dernier dessine = au-dessus). */
	bool HitTestButton(const FVector2D& ScreenPosition, FName& OutId) const;

protected:
	virtual void DrawHUD() override;

private:
	// Bandeau et outils
	void DrawTopBar(const AGaiaPlayerController* PC);
	bool DrawButton(FName Id, const FString& Label, float X, float Y, float W, float H, bool bActive, const FLinearColor& Accent);
	void DrawPanel(float X, float Y, float W, float H, const FLinearColor& Accent = FLinearColor(0.3f, 0.8f, 0.4f, 0.8f));
	void DrawBar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label);
	bool ProjectToScreen(const FVector& World, FVector2D& OutScreen) const;
	bool GetScreenBounds(const AActor* Actor, FBox2D& OutBox) const;
	void DrawBrackets(const FBox2D& Box, const FLinearColor& Color, float Thickness);
	void DrawGroundRing(const FVector& Center, float Radius, const FLinearColor& Color);

	// Monde
	void DrawCreatureLabels(const AGaiaPlayerCreature* Player, bool bAuto);
	void DrawWorldMarkers(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player);
	void DrawCursorTooltip(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player);

	// Mode Jouer
	void DrawPlayerPanel(const AGaiaPlayerCreature* Player, float X, float Y);
	void DrawMutationChoices(const AGaiaPlayerCreature* Player);
	float DrawTargetCard(const AGaiaPlayerController* PC, const AGaiaPlayerCreature* Player, AActor* Target, float X, float Y, bool bAuto);
	void DrawHelp();

	// Ecosysteme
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
	/** Danger relatif d'une creature pour le joueur : rapport de puissance. */
	static float ThreatRatio(const AGaiaCreature* Other, const AGaiaPlayerCreature* Player);

	TArray<FGaiaHudButton> Buttons;
	FVector2D MousePosition = FVector2D(-1.f, -1.f);

	// Mesures pour les courbes de population et l'evolution des traits.
	TMap<FName, TArray<int32>> PopulationHistory;
	float LastPopulationSample = -1000.f;
	TMap<FName, FVector4> TraitBaseline; // taille, vitesse, agressivite, perception de depart
};
