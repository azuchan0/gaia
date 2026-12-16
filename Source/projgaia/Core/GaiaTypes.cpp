// Projet GAIA - Fonctions utilitaires des types partages.
#include "Core/GaiaTypes.h"

FLinearColor GaiaBiome::GetColor(EGaiaBiome Biome)
{
	// Palette naturelle (valeurs sRGB, linearisees par M_GaiaTerrain) : bleus d'eau, verts fertiles, ocres et gris hostiles.
	switch (Biome)
	{
	case EGaiaBiome::DeepWater:	return FLinearColor(0.06f, 0.20f, 0.34f);
	case EGaiaBiome::Reef:		return FLinearColor(0.16f, 0.44f, 0.46f);
	case EGaiaBiome::Beach:		return FLinearColor(0.88f, 0.80f, 0.60f);
	case EGaiaBiome::Desert:	return FLinearColor(0.80f, 0.58f, 0.34f);
	case EGaiaBiome::Grassland:	return FLinearColor(0.40f, 0.58f, 0.20f);
	case EGaiaBiome::Forest:	return FLinearColor(0.18f, 0.37f, 0.15f);
	case EGaiaBiome::Swamp:		return FLinearColor(0.27f, 0.33f, 0.17f);
	case EGaiaBiome::Mountain:	return FLinearColor(0.47f, 0.43f, 0.39f);
	case EGaiaBiome::Snow:		return FLinearColor(0.94f, 0.96f, 0.99f);
	default:					return FLinearColor::Black;
	}
}

bool GaiaBiome::IsWater(EGaiaBiome Biome)
{
	return Biome == EGaiaBiome::DeepWater || Biome == EGaiaBiome::Reef;
}

FString GaiaBiome::GetName(EGaiaBiome Biome)
{
	switch (Biome)
	{
	case EGaiaBiome::DeepWater:	return TEXT("Ocean");
	case EGaiaBiome::Reef:		return TEXT("Recif");
	case EGaiaBiome::Beach:		return TEXT("Plage");
	case EGaiaBiome::Desert:	return TEXT("Desert");
	case EGaiaBiome::Grassland:	return TEXT("Prairie");
	case EGaiaBiome::Forest:	return TEXT("Foret");
	case EGaiaBiome::Swamp:		return TEXT("Marais");
	case EGaiaBiome::Mountain:	return TEXT("Montagne");
	case EGaiaBiome::Snow:		return TEXT("Neige");
	default:					return TEXT("?");
	}
}

FString GaiaBiome::GetPresetName(EGaiaWorldPreset Preset)
{
	switch (Preset)
	{
	case EGaiaWorldPreset::Archipelago:		return TEXT("Archipel humide");
	case EGaiaWorldPreset::Pangaea:			return TEXT("Pangee temperee");
	case EGaiaWorldPreset::AridHighlands:	return TEXT("Hautes terres arides");
	case EGaiaWorldPreset::Wetlands:		return TEXT("Marecages primordiaux");
	default:								return TEXT("Personnalise");
	}
}
