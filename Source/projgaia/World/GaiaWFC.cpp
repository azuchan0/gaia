// Projet GAIA - Partie 1 : implementation du Wave Function Collapse.
#include "World/GaiaWFC.h"

FGaiaWFC::FGaiaWFC()
{
	FMemory::Memzero(Adjacency, sizeof(Adjacency));

	// Chaque biome peut toujours toucher son semblable.
	for (int32 b = 0; b < NumBiomes; ++b)
	{
		Adjacency[b] |= (1 << b);
	}

	// Regles de voisinage (symetriques). Elles imposent des transitions credibles entre biomes.
	using B = EGaiaBiome;
	Allow(B::DeepWater, B::Reef);		// l'ocean ne touche que le recif
	Allow(B::Reef, B::Beach);			// le recif borde les plages...
	Allow(B::Reef, B::Swamp);			// ...ou les mangroves
	Allow(B::Beach, B::Desert);
	Allow(B::Beach, B::Grassland);
	Allow(B::Beach, B::Swamp);
	Allow(B::Beach, B::Forest);
	Allow(B::Desert, B::Grassland);
	Allow(B::Desert, B::Mountain);
	Allow(B::Grassland, B::Forest);
	Allow(B::Grassland, B::Swamp);
	Allow(B::Grassland, B::Mountain);
	Allow(B::Forest, B::Swamp);
	Allow(B::Forest, B::Mountain);
	Allow(B::Mountain, B::Snow);		// la neige n'apparait qu'au-dessus des montagnes
}

void FGaiaWFC::Allow(EGaiaBiome A, EGaiaBiome B)
{
	Adjacency[static_cast<int32>(A)] |= (1 << static_cast<int32>(B));
	Adjacency[static_cast<int32>(B)] |= (1 << static_cast<int32>(A));
}

bool FGaiaWFC::Solve(int32 Width, int32 Height, const TArray<float>& Priors, int32 Seed, int32 MaxAttempts,
	TArray<EGaiaBiome>& OutGrid, int32& OutAttemptsUsed) const
{
	check(Priors.Num() == Width * Height * NumBiomes);
	TArray<uint16> Masks;
	OutAttemptsUsed = 0;

	for (int32 Attempt = 0; Attempt < FMath::Max(1, MaxAttempts); ++Attempt)
	{
		OutAttemptsUsed = Attempt + 1;
		FRandomStream Rng(HashCombine(GetTypeHash(Seed), GetTypeHash(Attempt)));
		if (TrySolve(Width, Height, Priors, Rng, Masks))
		{
			OutGrid.SetNumUninitialized(Width * Height);
			for (int32 i = 0; i < Masks.Num(); ++i)
			{
				OutGrid[i] = static_cast<EGaiaBiome>(FMath::CountTrailingZeros(static_cast<uint32>(Masks[i])));
			}
			return true;
		}
	}
	return false;
}

bool FGaiaWFC::TrySolve(int32 Width, int32 Height, const TArray<float>& Priors, FRandomStream& Rng, TArray<uint16>& Masks) const
{
	const int32 NumCells = Width * Height;
	const uint16 AllMask = static_cast<uint16>((1 << NumBiomes) - 1);
	Masks.Init(AllMask, NumCells);

	TArray<int32> Stack;
	Stack.Reserve(NumCells);

	static const int32 DX[4] = { 1, -1, 0, 0 };
	static const int32 DY[4] = { 0, 0, 1, -1 };

	while (true)
	{
		// 1) OBSERVATION : cellule non resolue d'entropie minimale.
		int32 Best = INDEX_NONE;
		float BestEntropy = TNumericLimits<float>::Max();
		for (int32 i = 0; i < NumCells; ++i)
		{
			const uint16 M = Masks[i];
			if (FMath::CountBits(M) <= 1)
			{
				continue;
			}
			float Sum = 0.f;
			float SumWLogW = 0.f;
			for (int32 b = 0; b < NumBiomes; ++b)
			{
				if (M & (1 << b))
				{
					const float W = Priors[i * NumBiomes + b];
					Sum += W;
					SumWLogW += W * FMath::Loge(W);
				}
			}
			// Entropie de Shannon ponderee + petit bruit pour departager les egalites.
			const float Entropy = FMath::Loge(Sum) - SumWLogW / Sum + Rng.FRand() * 1e-4f;
			if (Entropy < BestEntropy)
			{
				BestEntropy = Entropy;
				Best = i;
			}
		}

		if (Best == INDEX_NONE)
		{
			return true; // toutes les cellules sont resolues
		}

		// 2) EFFONDREMENT : tirage pondere parmi les biomes encore possibles.
		{
			const uint16 M = Masks[Best];
			float Total = 0.f;
			for (int32 b = 0; b < NumBiomes; ++b)
			{
				if (M & (1 << b)) { Total += Priors[Best * NumBiomes + b]; }
			}
			float Pick = Rng.FRand() * Total;
			int32 Chosen = FMath::CountTrailingZeros(static_cast<uint32>(M));
			for (int32 b = 0; b < NumBiomes; ++b)
			{
				if (!(M & (1 << b))) { continue; }
				Pick -= Priors[Best * NumBiomes + b];
				if (Pick <= 0.f) { Chosen = b; break; }
			}
			Masks[Best] = static_cast<uint16>(1 << Chosen);
			Stack.Push(Best);
		}

		// 3) PROPAGATION des contraintes de voisinage.
		while (Stack.Num() > 0)
		{
			const int32 Cell = Stack.Pop(EAllowShrinking::No);
			const int32 CX = Cell % Width;
			const int32 CY = Cell / Width;

			uint16 Allowed = 0;
			for (int32 b = 0; b < NumBiomes; ++b)
			{
				if (Masks[Cell] & (1 << b)) { Allowed |= Adjacency[b]; }
			}

			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = CX + DX[d];
				const int32 NY = CY + DY[d];
				if (NX < 0 || NY < 0 || NX >= Width || NY >= Height) { continue; }
				const int32 N = NY * Width + NX;
				const uint16 NewMask = Masks[N] & Allowed;
				if (NewMask == 0)
				{
					return false; // contradiction
				}
				if (NewMask != Masks[N])
				{
					Masks[N] = NewMask;
					Stack.Push(N);
				}
			}
		}
	}
}
