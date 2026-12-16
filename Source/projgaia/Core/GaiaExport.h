#pragma once

#include "CoreMinimal.h"

namespace GaiaExport
{
	PROJGAIA_API FString GetExportRoot();

	PROJGAIA_API bool SaveGray16(const FString& Path, int32 Width, int32 Height, const TArray<uint16>& Pixels);

	PROJGAIA_API bool SaveGray8(const FString& Path, int32 Width, int32 Height, const TArray<uint8>& Pixels);

	PROJGAIA_API bool SaveColor(const FString& Path, int32 Width, int32 Height, const TArray<FColor>& Pixels);

	PROJGAIA_API bool SaveCSV(const FString& Path, int32 Width, int32 Height, TFunctionRef<FString(int32 X, int32 Y)> CellToString);
}
