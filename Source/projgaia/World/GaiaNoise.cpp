// Projet GAIA - Partie 1 : implementation du bruit de Perlin / fBm.
#include "World/GaiaNoise.h"

FGaiaPerlinNoise::FGaiaPerlinNoise(int32 Seed)
{
	// Table 0..255 melangee (Fisher-Yates) avec un generateur seede, puis dupliquee pour eviter les modulos.
	uint8 Base[256];
	for (int32 i = 0; i < 256; ++i)
	{
		Base[i] = static_cast<uint8>(i);
	}
	FRandomStream Rng(Seed);
	for (int32 i = 255; i > 0; --i)
	{
		const int32 j = Rng.RandRange(0, i);
		Swap(Base[i], Base[j]);
	}
	for (int32 i = 0; i < 512; ++i)
	{
		Perm[i] = Base[i & 255];
	}
}

float FGaiaPerlinNoise::Grad(int32 Hash, float X, float Y)
{
	// 8 directions de gradient.
	switch (Hash & 7)
	{
	case 0: return  X + Y;
	case 1: return -X + Y;
	case 2: return  X - Y;
	case 3: return -X - Y;
	case 4: return  X;
	case 5: return -X;
	case 6: return  Y;
	default: return -Y;
	}
}

float FGaiaPerlinNoise::Noise(float X, float Y) const
{
	const int32 Xi = FMath::FloorToInt(X);
	const int32 Yi = FMath::FloorToInt(Y);
	const float Xf = X - Xi;
	const float Yf = Y - Yi;
	const int32 Xa = Xi & 255;
	const int32 Ya = Yi & 255;

	const int32 AA = Perm[Perm[Xa] + Ya];
	const int32 AB = Perm[Perm[Xa] + Ya + 1];
	const int32 BA = Perm[Perm[Xa + 1] + Ya];
	const int32 BB = Perm[Perm[Xa + 1] + Ya + 1];

	const float U = Fade(Xf);
	const float V = Fade(Yf);

	const float X1 = FMath::Lerp(Grad(AA, Xf, Yf), Grad(BA, Xf - 1.f, Yf), U);
	const float X2 = FMath::Lerp(Grad(AB, Xf, Yf - 1.f), Grad(BB, Xf - 1.f, Yf - 1.f), U);
	return FMath::Lerp(X1, X2, V);
}

float FGaiaPerlinNoise::FBM(float X, float Y, int32 Octaves, float Lacunarity, float Persistence) const
{
	float Sum = 0.f;
	float Amplitude = 1.f;
	float Frequency = 1.f;
	float Norm = 0.f;
	for (int32 o = 0; o < Octaves; ++o)
	{
		// Decalage par octave pour casser les alignements autour de l'origine.
		Sum += Amplitude * Noise(X * Frequency + o * 17.13f, Y * Frequency + o * 31.71f);
		Norm += Amplitude;
		Amplitude *= Persistence;
		Frequency *= Lacunarity;
	}
	return Norm > 0.f ? Sum / Norm : 0.f;
}

float FGaiaPerlinNoise::Ridged(float X, float Y, int32 Octaves, float Lacunarity, float Persistence) const
{
	float Sum = 0.f;
	float Amplitude = 1.f;
	float Frequency = 1.f;
	float Norm = 0.f;
	for (int32 o = 0; o < Octaves; ++o)
	{
		const float N = 1.f - FMath::Abs(Noise(X * Frequency + o * 5.3f, Y * Frequency + o * 9.1f));
		Sum += Amplitude * N * N;
		Norm += Amplitude;
		Amplitude *= Persistence;
		Frequency *= Lacunarity;
	}
	return Norm > 0.f ? Sum / Norm : 0.f;
}
