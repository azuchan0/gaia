// Projet GAIA - Implementation de l'export PNG / CSV.
#include "Core/GaiaExport.h"

#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

namespace
{
	bool SaveRaw(const FString& Path, const void* Data, int64 Size, int32 Width, int32 Height, ERGBFormat Format, int32 BitDepth)
	{
		IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TSharedPtr<IImageWrapper> Wrapper = Module.CreateImageWrapper(EImageFormat::PNG);
		if (!Wrapper.IsValid() || !Wrapper->SetRaw(Data, Size, Width, Height, Format, BitDepth))
		{
			UE_LOG(LogTemp, Warning, TEXT("[GAIA] Echec d'encodage PNG : %s"), *Path);
			return false;
		}
		const TArray64<uint8> Compressed = Wrapper->GetCompressed();
		const bool bOk = FFileHelper::SaveArrayToFile(Compressed, *Path);
		UE_LOG(LogTemp, Log, TEXT("[GAIA] Export %s : %s"), bOk ? TEXT("OK") : TEXT("ECHEC"), *Path);
		return bOk;
	}
}

FString GaiaExport::GetExportRoot()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Gaia"));
}

bool GaiaExport::SaveGray16(const FString& Path, int32 Width, int32 Height, const TArray<uint16>& Pixels)
{
	check(Pixels.Num() == Width * Height);
	return SaveRaw(Path, Pixels.GetData(), Pixels.Num() * sizeof(uint16), Width, Height, ERGBFormat::Gray, 16);
}

bool GaiaExport::SaveGray8(const FString& Path, int32 Width, int32 Height, const TArray<uint8>& Pixels)
{
	check(Pixels.Num() == Width * Height);
	return SaveRaw(Path, Pixels.GetData(), Pixels.Num(), Width, Height, ERGBFormat::Gray, 8);
}

bool GaiaExport::SaveColor(const FString& Path, int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	check(Pixels.Num() == Width * Height);
	return SaveRaw(Path, Pixels.GetData(), Pixels.Num() * sizeof(FColor), Width, Height, ERGBFormat::BGRA, 8);
}

bool GaiaExport::SaveCSV(const FString& Path, int32 Width, int32 Height, TFunctionRef<FString(int32 X, int32 Y)> CellToString)
{
	FString Out;
	Out.Reserve(Width * Height * 6);
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			Out += CellToString(X, Y);
			Out += (X + 1 < Width) ? TEXT(",") : TEXT("\n");
		}
	}
	return FFileHelper::SaveStringToFile(Out, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
