#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Misc/PackageName.h"
#include "Core/GaiaTypes.h"
#include "GaiaDefaults.generated.h"

UCLASS()
class PROJGAIA_API UGaiaDefaults : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Gaia|Defaults")
	static TArray<FGaiaPlantSpecies> MakeDefaultPlantSpecies();

	UFUNCTION(BlueprintPure, Category = "Gaia|Defaults")
	static TArray<FGaiaMutation> MakeDefaultMutations();

	static constexpr const TCHAR* TerrainMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaTerrain.M_GaiaTerrain");
	static constexpr const TCHAR* WaterMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaWater.M_GaiaWater");
	static constexpr const TCHAR* VertexColorMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaVertexColor.M_GaiaVertexColor");
	static constexpr const TCHAR* CreatureMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaCreature.M_GaiaCreature");
	static constexpr const TCHAR* CreatureMeshFolder = TEXT("/Game/Gaia/Meshes/Creatures");
	static constexpr const TCHAR* VegetationMeshFolder = TEXT("/Game/Gaia/Meshes/Vegetation");

	static FString KitMeshPath(const TCHAR* Name);

	template <typename T>
	static T* LoadIfExists(const FString& ObjectPath)
	{
		const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
		if (!FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return LoadObject<T>(nullptr, *ObjectPath);
	}
};
