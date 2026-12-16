// Projet GAIA - Partie 3 : implementation du genome, du reseau de neurones et des operateurs genetiques.
#include "Fauna/GaiaGenome.h"

namespace
{
	float Gaussian(FRandomStream& Rng)
	{
		// Box-Muller
		const float U1 = FMath::Max(Rng.FRand(), 1e-6f);
		const float U2 = Rng.FRand();
		return FMath::Sqrt(-2.f * FMath::Loge(U1)) * FMath::Cos(2.f * PI * U2);
	}
}

FGaiaGenome GaiaGenetics::MakeRandom(FRandomStream& Rng)
{
	FGaiaGenome G;
	G.Weights.SetNumUninitialized(GaiaBrain::NumWeights);
	for (float& W : G.Weights)
	{
		W = Rng.FRandRange(-1.f, 1.f);
	}
	G.Size = Rng.FRandRange(0.8f, 1.2f);
	G.Speed = Rng.FRandRange(0.85f, 1.15f);
	G.Aggression = Rng.FRand();
	G.Sociability = Rng.FRand();
	G.Perception = Rng.FRandRange(0.8f, 1.2f);
	G.Generation = 0;
	return G;
}

FGaiaGenome GaiaGenetics::Crossover(const FGaiaGenome& A, const FGaiaGenome& B, FRandomStream& Rng)
{
	FGaiaGenome C = A;
	if (A.HasValidBrain() && B.HasValidBrain())
	{
		for (int32 i = 0; i < C.Weights.Num(); ++i)
		{
			C.Weights[i] = Rng.FRand() < 0.5f ? A.Weights[i] : B.Weights[i];
		}
	}
	const float T = Rng.FRand();
	C.Size = FMath::Lerp(A.Size, B.Size, T);
	C.Speed = FMath::Lerp(A.Speed, B.Speed, Rng.FRand());
	C.Aggression = FMath::Lerp(A.Aggression, B.Aggression, Rng.FRand());
	C.Sociability = FMath::Lerp(A.Sociability, B.Sociability, Rng.FRand());
	C.Perception = FMath::Lerp(A.Perception, B.Perception, Rng.FRand());
	C.Generation = FMath::Max(A.Generation, B.Generation);
	return C;
}

void GaiaGenetics::Mutate(FGaiaGenome& G, float Rate, float Strength, FRandomStream& Rng)
{
	if (!G.HasValidBrain())
	{
		G.Weights = MakeRandom(Rng).Weights;
	}
	for (float& W : G.Weights)
	{
		if (Rng.FRand() < Rate)
		{
			W = FMath::Clamp(W + Gaussian(Rng) * Strength, -4.f, 4.f);
		}
	}
	auto MutateTrait = [&](float& Value, float Min, float Max, float Scale)
	{
		if (Rng.FRand() < Rate * 2.f)
		{
			Value = FMath::Clamp(Value + Gaussian(Rng) * Strength * Scale, Min, Max);
		}
	};
	MutateTrait(G.Size, 0.6f, 1.8f, 0.25f);
	MutateTrait(G.Speed, 0.6f, 1.6f, 0.2f);
	MutateTrait(G.Aggression, 0.f, 1.f, 0.3f);
	MutateTrait(G.Sociability, 0.f, 1.f, 0.3f);
	MutateTrait(G.Perception, 0.5f, 1.6f, 0.2f);
}

const FGaiaScoredGenome* GaiaGenetics::TournamentSelect(const TArray<FGaiaScoredGenome>& Pool, int32 TournamentSize, FRandomStream& Rng)
{
	if (Pool.Num() == 0)
	{
		return nullptr;
	}
	const FGaiaScoredGenome* Best = nullptr;
	for (int32 i = 0; i < FMath::Max(1, TournamentSize); ++i)
	{
		const FGaiaScoredGenome& Candidate = Pool[Rng.RandRange(0, Pool.Num() - 1)];
		if (!Best || Candidate.Fitness > Best->Fitness)
		{
			Best = &Candidate;
		}
	}
	return Best;
}

void GaiaGenetics::Think(const FGaiaGenome& G, const float* Inputs, float* Outputs)
{
	using namespace GaiaBrain;
	if (!G.HasValidBrain())
	{
		for (int32 o = 0; o < NumOutputs; ++o) { Outputs[o] = 0.5f; }
		return;
	}

	// Couche cachee : tanh(W1 . x)
	float Hidden[NumHidden];
	for (int32 h = 0; h < NumHidden; ++h)
	{
		float Sum = 0.f;
		for (int32 i = 0; i < NumInputs; ++i)
		{
			Sum += G.Weights[h * NumInputs + i] * Inputs[i];
		}
		Hidden[h] = FMath::Tanh(Sum);
	}

	// Couche de sortie : sigmoide(W2 . [h, 1])
	const int32 Offset = NumInputs * NumHidden;
	for (int32 o = 0; o < NumOutputs; ++o)
	{
		const int32 Row = Offset + o * (NumHidden + 1);
		float Sum = G.Weights[Row + NumHidden]; // biais
		for (int32 h = 0; h < NumHidden; ++h)
		{
			Sum += G.Weights[Row + h] * Hidden[h];
		}
		Outputs[o] = 1.f / (1.f + FMath::Exp(-Sum));
	}
}
