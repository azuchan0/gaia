// Projet GAIA - Gameplay : controles point & clic vue de dessus (facon STR).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GaiaPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AGaiaCreatureAIController;
class AGaiaExhibitionCamera;
class AGaiaPlayerCreature;
struct FInputActionValue;

/** Objectif donne a la creature du joueur via le selecteur d'objectif. */
UENUM(BlueprintType)
enum class EGaiaObjective : uint8
{
	None,
	MoveTo		UMETA(DisplayName = "Aller ici"),
	Attack		UMETA(DisplayName = "Attaquer"),
	Eat			UMETA(DisplayName = "Manger"),
	Follow		UMETA(DisplayName = "Suivre"),
	Flee		UMETA(DisplayName = "Fuir")
};

/**
 * Deux modes :
 *  - JOUER : on incarne une creature.
 *      Clic gauche sur le sol : y aller (maintenu = suivre le curseur).
 *      Clic gauche sur une creature / une plante : la selectionner -> fiche + selecteur d'objectif
 *        (attaquer, suivre, fuir / manger, y aller).
 *      Clic droit : action rapide (attaquer la creature, manger la plante, aller au sol).
 *      Cartes de mutation : clic ou touches 1 / 2 / 3.
 *  - AUTO : la creature du joueur est pilotee par la meme IA que les PNJ et une camera "realisateur" filme
 *      l'ecosysteme ; clic sur une creature = la suivre, clic au sol = rendre la main au realisateur.
 *  Communs : Tab = changer de mode, + / - (pave numerique) ou boutons du bandeau = vitesse de simulation,
 *  Echap = deselectionner, molette = zoom, G = monde suivant, P = exporter, H = aide.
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

	/** Clic gauche : selectionner / se deplacer / boutons de l'interface. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> CommandAction;

	/** Clic droit : action rapide. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> QuickAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> StopAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> CancelAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> SpeedUpAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Input")
	TObjectPtr<UInputAction> SpeedDownAction;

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

	/** Vitesses de simulation proposees (bandeau du haut, touches + / -). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Simulation")
	TArray<float> TimeSpeeds = { 1.f, 2.f, 4.f, 8.f };

	// ---------------------------------------------------------------- Modes
	/** Mode automatique (ancien "mode exposition") : IA aux commandes, camera realisateur. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Joueur")
	bool IsInExhibitionMode() const { return bExhibitionMode; }

	UFUNCTION(BlueprintCallable, Category = "Gaia|Joueur")
	void SetExhibitionMode(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Gaia|Joueur")
	AGaiaExhibitionCamera* GetExhibitionCamera() const { return ExhibitionCamera; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Joueur")
	AGaiaPlayerCreature* GetPlayerCreature() const;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Simulation")
	void SetTimeSpeedIndex(int32 Index);

	int32 GetTimeSpeedIndex() const { return TimeSpeedIndex; }
	float GetTimeSpeed() const { return TimeSpeeds.IsValidIndex(TimeSpeedIndex) ? TimeSpeeds[TimeSpeedIndex] : 1.f; }

	// ---------------------------------------------------------------- Selection et objectif
	AActor* GetHoveredActor() const { return HoveredActor.Get(); }
	AActor* GetSelectedActor() const { return SelectedActor.Get(); }
	EGaiaObjective GetObjective() const { return Objective; }
	AActor* GetObjectiveTarget() const { return ObjectiveTarget.Get(); }
	FVector GetObjectiveLocation() const { return ObjectiveLocation; }

	/** Donne un objectif a la creature du joueur (Target pour attaquer / manger / suivre / fuir, Location pour aller). */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Joueur")
	void SetObjective(EGaiaObjective NewObjective, AActor* Target, FVector Location);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Joueur")
	void ClearSelection();

	/** Action d'un bouton de l'interface (identifiant donne par le HUD). */
	void HandleHudButton(FName ButtonId);

	bool IsHelpVisible() const { return bShowHelp; }
	void SetHelpVisible(bool bVisible) { bShowHelp = bVisible; }
	FVector GetLastClickLocation() const { return LastClickLocation; }
	float GetTimeSinceLastClick() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	void CreateDefaultInputAssets();
	void RegisterMappingContext();

	/** Creature ou plante sous le curseur (tolerance de quelques pixels autour des petites cibles). */
	AActor* PickActorUnderCursor() const;
	bool TraceGroundUnderCursor(FVector& OutGround) const;
	void UpdateObjective(float DeltaTime);
	void UpdateAutoPilot(float DeltaTime);

	void OnSelectPressed();
	void OnSelectHeld();
	void OnSelectReleased();
	void OnQuickAction();
	void OnZoom(const FInputActionValue& Value);
	void OnStop();
	void OnCancel();
	void OnSpeedUp();
	void OnSpeedDown();
	void OnChoose1();
	void OnChoose2();
	void OnChoose3();
	void OnToggleExhibition();
	void OnNextWorld();
	void OnExport();
	void OnToggleHelp();

	UPROPERTY(Transient)
	TObjectPtr<AGaiaExhibitionCamera> ExhibitionCamera;

	/** Cerveau de PNJ prete a la creature du joueur en mode automatique (ne possede aucun pion). */
	UPROPERTY(Transient)
	TObjectPtr<AGaiaCreatureAIController> AutoPilot;

	bool bExhibitionMode = false;
	bool bShowHelp = true;
	bool bHelpToggled = false;
	bool bDragMoving = false;
	int32 TimeSpeedIndex = 0;
	float PressTime = -100.f;
	float LastCommandTime = -100.f;
	float LastClickTime = -100.f;
	FVector LastClickLocation = FVector::ZeroVector;
	float AutoPilotAccumulator = 0.f;
	float AutoMutationDelay = 0.f;
	float ObjectiveAccumulator = 0.f;

	TWeakObjectPtr<AActor> HoveredActor;
	TWeakObjectPtr<AActor> SelectedActor;
	EGaiaObjective Objective = EGaiaObjective::None;
	TWeakObjectPtr<AActor> ObjectiveTarget;
	FVector ObjectiveLocation = FVector::ZeroVector;
};
