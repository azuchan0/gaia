// Projet GAIA - Partie 3 : gestion des populations et algorithme genetique.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "Fauna/GaiaGenome.h"
#include "Fauna/GaiaCreature.h"
#include "GaiaEvolutionManager.generated.h"

class AGaiaWorldGenerator;

/** Description d'une espece animale. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaSpeciesConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece")
	FName SpeciesId = TEXT("Espece");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece")
	EGaiaDiet Diet = EGaiaDiet::Herbivore;

	/** Classe (ou Blueprint enfant) instanciee pour cette espece. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece")
	TSubclassOf<AGaiaCreature> CreatureClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece")
	FLinearColor Color = FLinearColor::Gray;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Stats")
	float BaseHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Stats")
	float BaseDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Stats")
	float BaseSpeed = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Population", meta = (ClampMin = 0))
	int32 InitialCount = 20;

	/** En dessous, on reintroduit des individus issus de l'archive genetique (selection + croisement). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Population", meta = (ClampMin = 0))
	int32 MinPopulation = 8;

	/** Capacite de charge : au-dessus, plus de reproduction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Population", meta = (ClampMin = 1))
	int32 MaxPopulation = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Population")
	TArray<EGaiaBiome> SpawnBiomes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Population", meta = (ClampMin = 1))
	int32 StartLevelMin = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Espece|Population", meta = (ClampMin = 1))
	int32 StartLevelMax = 1;
};

/** Statistiques agregees des individus d'une generation (calculees a leur mort). */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaGenerationStats
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") int32 Generation = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") int32 Count = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float SumFitness = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float MaxFitness = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float SumLifetime = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float SumSize = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float SumSpeed = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float SumAggression = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats") float SumSociability = 0.f;

	float Avg(float Sum) const { return Count > 0 ? Sum / Count : 0.f; }
	float AvgFitness() const { return Avg(SumFitness); }
};

/** Etat d'evolution d'une espece. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaSpeciesRuntime
{
	GENERATED_BODY()

	/** Meilleurs genomes observes (pool de selection par tournoi). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	TArray<FGaiaScoredGenome> Archive;

	/** Historique par numero de generation (courbe de fitness). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	TArray<FGaiaGenerationStats> History;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	int32 Births = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	int32 Deaths = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	int32 HighestGeneration = 0;
};

/** Parametres de l'algorithme genetique. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaGAParams
{
	GENERATED_BODY()

	/** Probabilite qu'un gene mute. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 0, ClampMax = 1))
	float MutationRate = 0.12f;

	/** Amplitude (ecart-type) d'une mutation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 0, ClampMax = 2))
	float MutationStrength = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 1, ClampMax = 10))
	int32 TournamentSize = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 2, ClampMax = 100))
	int32 ArchiveSize = 16;

	/** Fraction d'energie au-dessus de laquelle un individu peut se reproduire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0, ClampMax = 1))
	float ReproductionEnergyRatio = 0.75f;

	/** Fraction d'energie depensee pour engendrer un petit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0, ClampMax = 1))
	float ReproductionCost = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0))
	float ReproductionCooldown = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0))
	float MinAgeForReproduction = 20.f;

	/** Rayon de recherche d'un partenaire (sinon reproduction asexuee par clonage mute). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0))
	float MateSearchRadius = 1500.f;
};

/**
 * Evolution "en continu" (steady-state) :
 *  - REPRODUCTION NATURELLE : un individu bien nourri engendre un petit (croisement avec un partenaire proche + mutation).
 *    Le numero de generation de l'enfant = max(parents) + 1.
 *  - SELECTION : a sa mort, chaque individu est note (fitness = survie, nourriture, chasse, descendance) et archive ;
 *    si une espece passe sous MinPopulation, des individus sont reintroduits par tournoi + croisement + mutation.
 *  - MESURE : statistiques par generation (courbe de fitness affichee dans le HUD) et export CSV.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Gaia Evolution Manager"))
class PROJGAIA_API AGaiaEvolutionManager : public AActor
{
	GENERATED_BODY()

public:
	AGaiaEvolutionManager();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Evolution")
	TArray<FGaiaSpeciesConfig> Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Evolution")
	FGaiaGAParams GA;

	/** Secondes entre deux passes de gestion (reproduction, reintroduction). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Evolution", meta = (ClampMin = 0.1))
	float ManagementInterval = 1.f;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Evolution")
	void InitializePopulation(int32 Seed);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Evolution")
	void ClearPopulation();

	UFUNCTION()
	void HandleCreatureDied(AGaiaCreature* Creature, AActor* Killer);

	const FGaiaSpeciesRuntime* GetRuntime(FName SpeciesId) const { return Runtime.Find(SpeciesId); }

	/** Ecrit la courbe de fitness par generation dans Saved/Gaia/Evolution/fitness_curve.csv. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportFitnessCurve() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	AGaiaCreature* SpawnCreature(const FGaiaSpeciesConfig& Config, const FGaiaGenome& Genome, const FVector& GroundLocation, int32 Level);
	void ManagePopulations();
	bool TryReproduce(AGaiaCreature* Parent, const FGaiaSpeciesConfig& Config, int32 Alive);
	FGaiaGenome BreedFromArchive(const FGaiaSpeciesRuntime& State);
	void AppendLogLine(const FString& Line) const;
	FString GetLogPath() const;

	UPROPERTY(Transient)
	TMap<FName, FGaiaSpeciesRuntime> Runtime;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AGaiaCreature>> Population;

	FRandomStream Rng;
	float ManagementAccumulator = 0.f;
	bool bInitialized = false;
};
