// Projet GAIA - Gameplay : HUD (stats joueur, choix de mutation, ecosysteme, courbes de fitness).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GaiaHUD.generated.h"

class AGaiaCreature;
class AGaiaPlayerCreature;
class AGaiaPlayerController;

/**
 * HUD dessine au Canvas (aucun asset UMG requis) :
 *  - panneau joueur (PV, energie, XP, niveau, capacites) et choix de mutation 1/2/3 ;
 *  - etiquettes au-dessus des creatures : niveau, barre de PV, etat (chasse, fuite...), capacites,
 *    alerte DANGER si la creature est nettement plus forte que le joueur ;
 *  - panneau ecosysteme (monde, flore, populations) et courbes de fitness par generation ;
 *  - mode exposition : habillage plein ecran pour une presentation publique.
 */
UCLASS()
class PROJGAIA_API AGaiaHUD : public AHUD
{
	GENERATED_BODY()

public:
	/** Distance max a laquelle les etiquettes de creatures sont affichees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|HUD")
	float LabelMaxDistance = 7000.f;

protected:
	virtual void DrawHUD() override;

private:
	void DrawPlayerPanel(const AGaiaPlayerCreature* Player);
	void DrawMutationChoices(const AGaiaPlayerCreature* Player);
	void DrawCreatureLabels(const AGaiaPlayerCreature* Player, bool bExhibition);
	void DrawEcosystemPanel(float X, float Y);
	void DrawFitnessGraph(float X, float Y, float W, float H);
	void DrawClickMarker(const AGaiaPlayerController* PC);
	void DrawHelp();
	void DrawExhibitionOverlay(const AGaiaPlayerController* PC);

	void DrawPanel(float X, float Y, float W, float H);
	void DrawBar(float X, float Y, float W, float H, float Ratio, const FLinearColor& Color, const FString& Label);
	static FString AbilityLetters(const AGaiaCreature* Creature);
	static FString StateLabel(const AGaiaCreature* Creature);
	static FLinearColor SpeciesColor(FName SpeciesId);
};
