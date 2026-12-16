// Projet GAIA - Partie 1 : bruit de Perlin 2D et bruit fractal (fBm).
#pragma once

#include "CoreMinimal.h"

/**
 * Bruit de Perlin "ameliore" (Ken Perlin, 2002) en 2D, avec une table de permutation melangee par graine
 * pour que le resultat soit 100 % reproductible.
 */
class PROJGAIA_API FGaiaPerlinNoise
{
public:
	explicit FGaiaPerlinNoise(int32 Seed);

	/** Bruit de Perlin brut, environ dans [-1, 1]. */
	float Noise(float X, float Y) const;

	/**
	 * Fractional Brownian Motion : somme de Octaves bruits de frequence croissante (x Lacunarity)
	 * et d'amplitude decroissante (x Persistence = rugosite). Resultat normalise environ dans [-1, 1].
	 */
	float FBM(float X, float Y, int32 Octaves, float Lacunarity, float Persistence) const;

	/** Variante "ridged" (cretes) : 1 - |bruit|, utile pour des chaines de montagnes. Resultat dans [0, 1]. */
	float Ridged(float X, float Y, int32 Octaves, float Lacunarity, float Persistence) const;

private:
	static float Fade(float T) { return T * T * T * (T * (T * 6.f - 15.f) + 10.f); }
	static float Grad(int32 Hash, float X, float Y);

	uint8 Perm[512];
};
