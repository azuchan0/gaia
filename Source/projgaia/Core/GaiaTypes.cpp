// Projet GAIA - Fonctions utilitaires des types partages.
#include "Core/GaiaTypes.h"

FLinearColor GaiaBiome::GetColor(EGaiaBiome Biome)
{
	// Palette lisible : l'eau en bleus, les zones fertiles en verts, les zones hostiles en ocres/gris.
	switch (Biome)
	{
	case EGaiaBiome::DeepWater:	return FLinearColor(0.02f, 0.08f, 0.30f);
	case EGaiaBiome::Reef:		return FLinearColor(0.05f, 0.35f, 0.45f);
	case EGaiaBiome::Beach:		return FLinearColor(0.80f, 0.72f, 0.45f);
	case EGaiaBiome::Desert:	return FLinearColor(0.75f, 0.50f, 0.22f);
	case EGaiaBiome::Grassland:	return FLinearColor(0.35f, 0.60f, 0.18f);
	case EGaiaBiome::Forest:	return FLinearColor(0.08f, 0.32f, 0.10f);
	case EGaiaBiome::Swamp:		return FLinearColor(0.20f, 0.28f, 0.16f);
	case EGaiaBiome::Mountain:	return FLinearColor(0.38f, 0.34f, 0.32f);
	case EGaiaBiome::Snow:		return FLinearColor(0.92f, 0.94f, 0.98f);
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
