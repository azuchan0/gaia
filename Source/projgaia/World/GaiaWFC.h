// Projet GAIA - Partie 1 : Wave Function Collapse sur une grille de tuiles de biomes.
#pragma once

#include "CoreMinimal.h"
#include "Core/GaiaTypes.h"

/**
 * Solveur Wave Function Collapse "simple tiled model" (M. Gumin) applique aux biomes.
 *
 * - Chaque cellule commence en superposition de tous les biomes (masque de bits).
 * - On "observe" la cellule de plus faible entropie de Shannon, on y tire un biome pondere par les a priori
 *   (issus du bruit fractal : altitude + humidite), puis on propage les contraintes de voisinage.
 * - Les contraintes garantissent par exemple : ocean -> recif -> plage -> terres, jamais de neige contre le desert.
 * - En cas de contradiction on recommence avec une autre sous-graine.
 */
class PROJGAIA_API FGaiaWFC
{
public:
	static constexpr int32 NumBiomes = static_cast<int32>(EGaiaBiome::Count);

	FGaiaWFC();

	/**
	 * @param Width, Height  Taille de la grille.
	 * @param Priors         Width*Height*NumBiomes poids (>0) : probabilite a priori de chaque biome par cellule.
	 * @param Seed           Graine (reproductibilite).
	 * @param MaxAttempts    Essais avant abandon.
	 * @param OutGrid        Resultat (Width*Height biomes).
	 * @return true si une solution respectant toutes les contraintes a ete trouvee.
	 */
	bool Solve(int32 Width, int32 Height, const TArray<float>& Priors, int32 Seed, int32 MaxAttempts,
		TArray<EGaiaBiome>& OutGrid, int32& OutAttemptsUsed) const;

	/** Vrai si les deux biomes peuvent etre voisins. */
	bool AreCompatible(EGaiaBiome A, EGaiaBiome B) const
	{
		return (Adjacency[static_cast<int32>(A)] >> static_cast<int32>(B)) & 1;
	}

private:
	/** Declare une compatibilite symetrique. */
	void Allow(EGaiaBiome A, EGaiaBiome B);

	bool TrySolve(int32 Width, int32 Height, const TArray<float>& Priors, FRandomStream& Rng, TArray<uint16>& Masks) const;

	/** Adjacency[b] = masque des biomes autorises a cote du biome b. */
	uint16 Adjacency[NumBiomes];
};
