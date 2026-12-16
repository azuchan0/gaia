// Projet GAIA - Gameplay : GameMode qui orchestre Monde -> Flore -> Faune.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/GaiaTypes.h"
#include "GaiaGameMode.generated.h"

class AGaiaWorldGenerator;
class AGaiaFloraManager;
class AGaiaEvolutionManager;

/**
 * Ordre de demarrage (boucle ecosystemique du sujet) :
 *   1. Monde (partie 1) : genere la heightmap, l'humidite et les biomes WFC.
 *   2. Flore (partie 2) : initialise les automates a partir du monde et plante les L-systems.
 *   3. Faune (partie 3) : peuple le monde ; les animaux broutent la flore qui, fertilisee, repousse.
 * Fonctionne dans un niveau vide : les systemes absents et l'eclairage sont crees automatiquement.
 * Si un AGaiaWorldGenerator est pose dans le niveau, ses reglages (preset, seed) sont respectes.
 */
UCLASS()
class PROJGAIA_API AGaiaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGaiaGameMode();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Systemes")
	TSubclassOf<AGaiaWorldGenerator> WorldGeneratorClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Systemes")
	TSubclassOf<AGaiaFloraManager> FloraManagerClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Systemes")
	TSubclassOf<AGaiaEvolutionManager> EvolutionManagerClass;

	/** Preset utilise si aucun generateur n'est pose dans le niveau. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Monde")
	EGaiaWorldPreset StartPreset = EGaiaWorldPreset::Pangaea;

	/** Graine de depart (0 = aleatoire a chaque partie). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Monde")
	int32 StartSeed = 0;

	/** Cree soleil, ciel, atmosphere et brouillard si le niveau n'en contient pas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Monde")
	bool bSpawnEnvironmentIfMissing = true;

	/** Exposition fixe (EV) du post-process cree automatiquement : evite la surexposition de l'auto-exposition
	 *  avec un soleil de faible intensite. Positif = plus clair. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Monde")
	float ExposureBias = -1.5f;

	/** Banque de mutations disponibles (editable dans un Blueprint enfant). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Mutations")
	TArray<FGaiaMutation> MutationPool;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gaia|Joueur", meta = (ClampMin = 0))
	float PlayerRespawnDelay = 2.5f;

	/** Regenere tout l'ecosysteme avec un autre preset / une autre graine. */
	UFUNCTION(BlueprintCallable, Category = "Gaia")
	void RegenerateWorld(EGaiaWorldPreset Preset, int32 Seed);

	/** Passe au preset suivant avec une nouvelle graine (demonstration des 3+ configurations). */
	UFUNCTION(BlueprintCallable, Category = "Gaia")
	void CycleWorldPreset();

	/** Exporte toutes les cartes (monde, biomasse, courbe de fitness). */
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
	/**
	 * Options de ligne de commande (demonstration / capture du dossier) :
	 *   -GaiaPreset=Archipelago|Pangaea|AridHighlands|Wetlands  -GaiaSeed=N  -GaiaTimeScale=X
	 *   -GaiaCapture=Nom [-GaiaShotInterval=S]  : captures d'ecran periodiques dans Saved/Gaia/Captures/Nom
	 *   -GaiaQuitAfter=S                         : exporte tout puis quitte apres S secondes simulees
	 *   -GaiaExportPlantMeshes                   : exporte les meshs L-system en .obj
	 */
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
