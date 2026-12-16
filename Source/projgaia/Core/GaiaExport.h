// Projet GAIA - Export des cartes de donnees (PNG / CSV) pour l'interoperabilite entre les parties.
#pragma once

#include "CoreMinimal.h"

namespace GaiaExport
{
	/** Dossier racine des exports : <Projet>/Saved/Gaia/ */
	PROJGAIA_API FString GetExportRoot();

	/** Ecrit une image en niveaux de gris 16 bits (heightmap importable dans un Landscape Unreal). */
	PROJGAIA_API bool SaveGray16(const FString& Path, int32 Width, int32 Height, const TArray<uint16>& Pixels);

	/** Ecrit une image en niveaux de gris 8 bits. */
	PROJGAIA_API bool SaveGray8(const FString& Path, int32 Width, int32 Height, const TArray<uint8>& Pixels);

	/** Ecrit une image couleur (masque RGB de biomes, previsualisation...). */
	PROJGAIA_API bool SaveColor(const FString& Path, int32 Width, int32 Height, const TArray<FColor>& Pixels);

	/** Convertit une grille de flottants [0,1] en CSV lisible par Python / Blender / tableur. */
	PROJGAIA_API bool SaveCSV(const FString& Path, int32 Width, int32 Height, TFunctionRef<FString(int32 X, int32 Y)> CellToString);
}
