#pragma once

#include "CoreMinimal.h"
#include "Core/GaiaTypes.h"

struct PROJGAIA_API FGaiaMeshData
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FLinearColor> Colors;

	void AddTriangle(int32 A, int32 B, int32 C, const FVector& OutwardHint);
	void Reset();
};

class PROJGAIA_API FGaiaLSystem
{
public:
	static FString Expand(const FGaiaPlantSpecies& Species, FRandomStream& Rng, int32 MaxLength = 30000);

	static void BuildMesh(const FString& Word, const FGaiaPlantSpecies& Species, FRandomStream& Rng, FGaiaMeshData& Out,
		int32 CylinderSides = 6);
};
