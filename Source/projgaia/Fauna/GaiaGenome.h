#pragma once

#include "CoreMinimal.h"
#include "GaiaGenome.generated.h"

namespace GaiaBrain
{
	enum EInput : int32
	{
		In_Energy,
		In_Health,
		In_LocalBiomass,
		In_FoodProximity,
		In_ThreatProximity,
		In_ThreatPower,
		In_PreyProximity,
		In_PreyPower,
		In_Neighbors,
		In_Bias,
		NumInputs
	};

	enum EOutput : int32
	{
		Out_Eat,
		Out_Flee,
		Out_Hunt,
		Out_Wander,
		NumOutputs
	};

	constexpr int32 NumHidden = 6;
	constexpr int32 NumWeights = NumInputs * NumHidden + (NumHidden + 1) * NumOutputs;
}

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaGenome
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	TArray<float> Weights;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0.6, ClampMax = 1.8))
	float Size = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0.6, ClampMax = 1.6))
	float Speed = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0, ClampMax = 1))
	float Aggression = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0, ClampMax = 1))
	float Sociability = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0.5, ClampMax = 1.6))
	float Perception = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	int32 Generation = 0;

	bool HasValidBrain() const { return Weights.Num() == GaiaBrain::NumWeights; }
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaScoredGenome
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	FGaiaGenome Genome;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	float Fitness = 0.f;
};

namespace GaiaGenetics
{
	PROJGAIA_API FGaiaGenome MakeRandom(FRandomStream& Rng);

	PROJGAIA_API FGaiaGenome Crossover(const FGaiaGenome& A, const FGaiaGenome& B, FRandomStream& Rng);

	PROJGAIA_API void Mutate(FGaiaGenome& G, float Rate, float Strength, FRandomStream& Rng);

	PROJGAIA_API const FGaiaScoredGenome* TournamentSelect(const TArray<FGaiaScoredGenome>& Pool, int32 TournamentSize, FRandomStream& Rng);

	PROJGAIA_API void Think(const FGaiaGenome& G, const float* Inputs, float* Outputs);
}
