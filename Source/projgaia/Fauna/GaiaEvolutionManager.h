#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "Fauna/GaiaGenome.h"
#include "Fauna/GaiaCreature.h"
#include "GaiaEvolutionManager.generated.h"

class AGaiaWorldGenerator;

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaSpeciesConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	FName SpeciesId = TEXT("Species");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	EGaiaDiet Diet = EGaiaDiet::Herbivore;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	TSubclassOf<AGaiaCreature> CreatureClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	FLinearColor Color = FLinearColor::Gray;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Stats")
	float BaseHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Stats")
	float BaseDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Stats")
	float BaseSpeed = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Population", meta = (ClampMin = 0))
	int32 InitialCount = 20;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Population", meta = (ClampMin = 0))
	int32 MinPopulation = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Population", meta = (ClampMin = 1))
	int32 MaxPopulation = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Population")
	TArray<EGaiaBiome> SpawnBiomes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Population", meta = (ClampMin = 1))
	int32 StartLevelMin = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species|Population", meta = (ClampMin = 1))
	int32 StartLevelMax = 1;
};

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

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaSpeciesRuntime
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	TArray<FGaiaScoredGenome> Archive;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	TArray<FGaiaGenerationStats> History;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	int32 Births = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	int32 Deaths = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evolution")
	int32 HighestGeneration = 0;
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaGAParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 0, ClampMax = 1))
	float MutationRate = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 0, ClampMax = 2))
	float MutationStrength = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 1, ClampMax = 10))
	int32 TournamentSize = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GA", meta = (ClampMin = 2, ClampMax = 100))
	int32 ArchiveSize = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0, ClampMax = 1))
	float ReproductionEnergyRatio = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0, ClampMax = 1))
	float ReproductionCost = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0))
	float ReproductionCooldown = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0))
	float MinAgeForReproduction = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reproduction", meta = (ClampMin = 0))
	float MateSearchRadius = 1500.f;
};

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Evolution", meta = (ClampMin = 0.1))
	float ManagementInterval = 1.f;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Evolution")
	void InitializePopulation(int32 Seed);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Evolution")
	void ClearPopulation();

	UFUNCTION()
	void HandleCreatureDied(AGaiaCreature* Creature, AActor* Killer);

	const FGaiaSpeciesRuntime* GetRuntime(FName SpeciesId) const { return Runtime.Find(SpeciesId); }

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
