#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/GaiaTypes.h"
#include "GaiaGameMode.generated.h"

class AGaiaWorldGenerator;
class AGaiaFloraManager;
class AGaiaEvolutionManager;

UCLASS()
class PROJGAIA_API AGaiaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGaiaGameMode();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Systems")
	TSubclassOf<AGaiaWorldGenerator> WorldGeneratorClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Systems")
	TSubclassOf<AGaiaFloraManager> FloraManagerClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Systems")
	TSubclassOf<AGaiaEvolutionManager> EvolutionManagerClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|World")
	EGaiaWorldPreset StartPreset = EGaiaWorldPreset::Pangaea;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|World")
	int32 StartSeed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|World")
	bool bSpawnEnvironmentIfMissing = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|World")
	float ExposureBias = -1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Mutations")
	TArray<FGaiaMutation> MutationPool;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Player", meta = (ClampMin = 0))
	float PlayerRespawnDelay = 2.5f;

	UFUNCTION(BlueprintCallable, Category = "Gaia")
	void RegenerateWorld(EGaiaWorldPreset Preset, int32 Seed);

	UFUNCTION(BlueprintCallable, Category = "Gaia")
	void CycleWorldPreset();

	UFUNCTION(BlueprintCallable, Category = "Gaia")
	void ExportAll();

	void NotifyPlayerCreatureDied(APlayerController* PC);

	UFUNCTION(BlueprintPure, Category = "Gaia")
	int32 GetPlayerDeaths() const { return PlayerDeaths; }

	AGaiaWorldGenerator* GetWorldGenerator() const { return WorldGenerator; }
	AGaiaFloraManager* GetFloraManager() const { return FloraManager; }
	AGaiaEvolutionManager* GetEvolutionManager() const { return EvolutionManager; }

protected:
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

private:
	void ApplyCommandLine();
	void TakeCaptureShot();

	bool bCommandLineWorld = false;
	FString CaptureName;
	int32 CaptureIndex = 0;
	FTimerHandle CaptureTimer;

	void EnsureEnvironment();
	void EnsureEcosystem();
	void StartLife();
	FTransform FindPlayerSpawnTransform();

	UPROPERTY(Transient)
	TObjectPtr<AGaiaWorldGenerator> WorldGenerator;

	UPROPERTY(Transient)
	TObjectPtr<AGaiaFloraManager> FloraManager;

	UPROPERTY(Transient)
	TObjectPtr<AGaiaEvolutionManager> EvolutionManager;

	int32 PlayerDeaths = 0;
	bool bLifeStarted = false;
};
