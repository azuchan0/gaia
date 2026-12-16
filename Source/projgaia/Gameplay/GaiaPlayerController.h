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

UENUM(BlueprintType)
enum class EGaiaObjective : uint8
{
	None,
	MoveTo		UMETA(DisplayName = "Move here"),
	Attack		UMETA(DisplayName = "Attack"),
	Eat			UMETA(DisplayName = "Eat"),
	Follow		UMETA(DisplayName = "Follow"),
	Flee		UMETA(DisplayName = "Flee")
};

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Simulation")
	TArray<float> TimeSpeeds = { 1.f, 2.f, 4.f, 8.f };

	UFUNCTION(BlueprintPure, Category = "Gaia|Player")
	bool IsInExhibitionMode() const { return bExhibitionMode; }

	UFUNCTION(BlueprintCallable, Category = "Gaia|Player")
	void SetExhibitionMode(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Gaia|Player")
	AGaiaExhibitionCamera* GetExhibitionCamera() const { return ExhibitionCamera; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Player")
	AGaiaPlayerCreature* GetPlayerCreature() const;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Simulation")
	void SetTimeSpeedIndex(int32 Index);

	int32 GetTimeSpeedIndex() const { return TimeSpeedIndex; }
	float GetTimeSpeed() const { return TimeSpeeds.IsValidIndex(TimeSpeedIndex) ? TimeSpeeds[TimeSpeedIndex] : 1.f; }

	AActor* GetHoveredActor() const { return HoveredActor.Get(); }
	AActor* GetSelectedActor() const { return SelectedActor.Get(); }
	EGaiaObjective GetObjective() const { return Objective; }
	AActor* GetObjectiveTarget() const { return ObjectiveTarget.Get(); }
	FVector GetObjectiveLocation() const { return ObjectiveLocation; }

	UFUNCTION(BlueprintCallable, Category = "Gaia|Player")
	void SetObjective(EGaiaObjective NewObjective, AActor* Target, FVector Location);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Player")
	void ClearSelection();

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
