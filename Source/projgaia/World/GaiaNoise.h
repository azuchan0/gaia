#pragma once

#include "CoreMinimal.h"

class PROJGAIA_API FGaiaPerlinNoise
{
public:
	explicit FGaiaPerlinNoise(int32 Seed);

	float Noise(float X, float Y) const;

	float FBM(float X, float Y, int32 Octaves, float Lacunarity, float Persistence) const;

	float Ridged(float X, float Y, int32 Octaves, float Lacunarity, float Persistence) const;

private:
	static float Fade(float T) { return T * T * T * (T * (T * 6.f - 15.f) + 10.f); }
	static float Grad(int32 Hash, float X, float Y);

	uint8 Perm[512];
};
