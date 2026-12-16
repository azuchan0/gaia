// Projet GAIA - Gameplay : controles point & clic vue de dessus (facon STR).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GaiaPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AGaiaExhibitionCamera;
class AGaiaPlayerCreature;
struct FInputActionValue;

/**
 * Controles :
 *   Clic gauche / droit (maintenu possible) : se deplacer, attaquer la creature visee, manger la plante visee
 *   Molette : zoom          1 / 2 / 3 : choisir une mutation        S : stop
 *   Tab : mode exposition   G : monde suivant (autre preset)        P : exporter les cartes     H : aide
 *
 * Les Input Actions sont creees a l'execution si aucun asset n'est assigne : le projet fonctionne sans asset,
 * mais un designer peut fournir ses propres IA_ / IMC_ dans un Blueprint enfant.
 */
UCLASS()
class PROJGAIA_API AGaiaPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGaiaPlayerController();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> CommandAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> StopAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TArray<TObjectPtr<UInputAction>> ChooseMutationActions;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> ExhibitionAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> NextWorldAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> ExportAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> HelpAction;

	UFUNCTION(BlueprintPure, Category = "Gaia|Joueur")
	bool IsInExhibitionMode() const { return bExhibitionMode; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Joueur")
	AGaiaExhibitionCamera* GetExhibitionCamera() const { return ExhibitionCamera; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Joueur")
	AGaiaPlayerCreature* GetPlayerCreature() const;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Joueur")
	void SetExhibitionMode(bool bEnabled);

	bool IsHelpVisible() const { return bShowHelp; }
	void SetHelpVisible(bool bVisible) { bShowHelp = bVisible; }
	FVector GetLastClickLocation() const { return LastClickLocation; }
	float GetTimeSinceLastClick() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	void CreateDefaultInputAssets();
	void RegisterMappingContext();

	void OnCommand();
	void OnZoom(const FInputActionValue& Value);
	void OnStop();
	void OnChoose1();
	void OnChoose2();
	void OnChoose3();
	void OnToggleExhibition();
	void OnNextWorld();
	void OnExport();
	void OnToggleHelp();

	UPROPERTY(Transient)
	TObjectPtr<AGaiaExhibitionCamera> ExhibitionCamera;

	bool bExhibitionMode = false;
	bool bShowHelp = true;
	float LastCommandTime = -100.f;
	float LastClickTime = -100.f;
	FVector LastClickLocation = FVector::ZeroVector;
};
