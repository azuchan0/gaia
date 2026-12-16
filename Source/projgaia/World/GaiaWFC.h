#pragma once

#include "CoreMinimal.h"
#include "Core/GaiaTypes.h"

class PROJGAIA_API FGaiaWFC
{
public:
	static constexpr int32 NumBiomes = static_cast<int32>(EGaiaBiome::Count);

	FGaiaWFC();

	bool Solve(int32 Width, int32 Height, const TArray<float>& Priors, int32 Seed, int32 MaxAttempts,
		TArray<EGaiaBiome>& OutGrid, int32& OutAttemptsUsed) const;

	bool AreCompatible(EGaiaBiome A, EGaiaBiome B) const
	{
		return (Adjacency[static_cast<int32>(A)] >> static_cast<int32>(B)) & 1;
	}

private:
	void Allow(EGaiaBiome A, EGaiaBiome B);

	bool TrySolve(int32 Width, int32 Height, const TArray<float>& Priors, FRandomStream& Rng, TArray<uint16>& Masks) const;

	uint16 Adjacency[NumBiomes];
};
