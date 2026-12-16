#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "GaiaFloraManager.generated.h"

class AGaiaWorldGenerator;
class AGaiaPlant;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaLeniaParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 2, ClampMax = 10))
	int32 KernelRadius = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0.01, ClampMax = 0.6))
	float Mu = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0.005, ClampMax = 0.2))
	float Sigma = 0.045f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0.01, ClampMax = 0.5))
	float Dt = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0, ClampMax = 0.3))
	float HumidityInfluence = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0, ClampMax = 3))
	float NutrientBoost = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0, ClampMax = 0.01))
	float SporeChance = 0.0004f;
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaLifeParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 BirthMin = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 BirthMax = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 SurviveMin = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 SurviveMax = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 1))
	float MinHumidity = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 1, ClampMax = 20))
	int32 StepEvery = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 2))
	float MossContamination = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 1))
	float DecompositionNutrient = 0.35f;
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaCoralParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Coral", meta = (ClampMin = 0, ClampMax = 1))
	float SpreadRate = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Coral", meta = (ClampMin = 0, ClampMax = 1))
	float DeathRate = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Coral", meta = (ClampMin = 1, ClampMax = 20))
	int32 StepEvery = 2;
};

UCLASS(Blueprintable, meta = (DisplayName = "Gaia Flora Manager"))
class PROJGAIA_API AGaiaFloraManager : public AActor
{
	GENERATED_BODY()

public:
	AGaiaFloraManager();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automata")
	FGaiaLeniaParams Lenia;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automata")
	FGaiaLifeParams Mycelium;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automata")
	FGaiaCoralParams Coral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automata", meta = (ClampMin = 0.03))
	float StepInterval = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automata")
	bool bPaintTerrain = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plants")
	TArray<FGaiaPlantSpecies> Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plants")
	TSubclassOf<AGaiaPlant> PlantClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plants")
	TObjectPtr<UMaterialInterface> PlantMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plants", meta = (ClampMin = 0))
	int32 MaxPlants = 160;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plants", meta = (ClampMin = 0.1))
	float SeedDispersalInterval = 2.f;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Flora")
	void InitializeFromWorld(AGaiaWorldGenerator* InWorld, int32 Seed);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Flora")
	void ClearAll();

	UFUNCTION(BlueprintPure, Category = "Gaia|Flora")
	float GetBiomassAt(const FVector& Location) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Flora")
	FVector GetBiomassGradient(const FVector& Location, int32 SampleRadiusCells = 3) const;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Flora")
	float ConsumeBiomass(const FVector& Location, float Amount);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Flora")
	void Fertilize(const FVector& Location, float Amount);

	UFUNCTION(BlueprintPure, Category = "Gaia|Flora")
	float GetTotalBiomass() const { return TotalBiomass; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Flora")
	int32 GetPlantCount() const;

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportBiomassMap() const;

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportSpeciesMeshes() const;

	FString GetDescription() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	int32 Idx(int32 X, int32 Y) const { return Y * Res + X; }
	bool InBounds(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Res && Y < Res; }

	void BuildKernel();
	void StepLenia();
	void StepMycelium();
	void StepCoral();
	void UpdateBiomassAndOverlay();
	void UpdatePlants();
	void SeedPatch(TArray<float>& Grid, int32 CX, int32 CY, int32 Radius, float MaxValue);
	AGaiaPlant* SpawnPlant(int32 SpeciesIndex, const FVector& Location, float InitialGrowth);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AGaiaPlant>> Plants;

	TWeakObjectPtr<AGaiaWorldGenerator> WorldGen;
	FRandomStream Rng;
	int32 Res = 0;
	int32 StepCount = 0;
	float StepAccumulator = 0.f;
	float DispersalAccumulator = 0.f;
	float TotalBiomass = 0.f;

	TArray<float> Moss, MossNext;
	TArray<uint8> Fungus, FungusNext;
	TArray<uint8> CoralCells, CoralNext;
	TArray<float> Nutrients;
	TArray<float> MossSuitability;
	TArray<float> Humidity;
	TArray<uint8> IsReef;
	TArray<float> Biomass;
	TArray<FLinearColor> Overlay;

	struct FKernelTap { int32 DX; int32 DY; float W; };
	TArray<FKernelTap> Kernel;
};
