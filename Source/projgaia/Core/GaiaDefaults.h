// Projet GAIA - Donnees par defaut (especes vegetales, banque de mutations).
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Misc/PackageName.h"
#include "Core/GaiaTypes.h"
#include "GaiaDefaults.generated.h"

/**
 * Contenu par defaut du projet, construit en C++ pour que le projet tourne sans aucun asset.
 * Les GameMode / FloraManager copient ces valeurs dans des proprietes editables :
 * un designer peut tout modifier dans un Blueprint enfant sans toucher au code.
 */
UCLASS()
class PROJGAIA_API UGaiaDefaults : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 4 especes : Arbre-Gaia (L-system stochastique), Corail, Mycelium, Cactus. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Defaults")
	static TArray<FGaiaPlantSpecies> MakeDefaultPlantSpecies();

	/** Banque de mutations modulaires (morceaux de meshs basiques sur le rig commun). */
	UFUNCTION(BlueprintPure, Category = "Gaia|Defaults")
	static TArray<FGaiaMutation> MakeDefaultMutations();

	/** Chemins des assets du projet (crees par Tools/unreal_setup_assets.py). */
	static constexpr const TCHAR* TerrainMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaTerrain.M_GaiaTerrain");
	static constexpr const TCHAR* WaterMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaWater.M_GaiaWater");
	static constexpr const TCHAR* VertexColorMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaVertexColor.M_GaiaVertexColor");
	static constexpr const TCHAR* CreatureMaterialPath = TEXT("/Game/Gaia/Materials/M_GaiaCreature.M_GaiaCreature");
	static constexpr const TCHAR* CreatureMeshFolder = TEXT("/Game/Gaia/Meshes/Creatures");
	static constexpr const TCHAR* VegetationMeshFolder = TEXT("/Game/Gaia/Meshes/Vegetation");

	/** Chemin objet d'un mesh du kit de creature : SM_Gaia_<Name>. */
	static FString KitMeshPath(const TCHAR* Name);

	/** Charge un asset seulement s'il existe (aucun avertissement sinon) : le projet reste jouable sans assets. */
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
