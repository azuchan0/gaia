#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "ProceduralMeshComponent.h"
#include "World/GaiaNoise.h"
#include "GaiaWorldGenerator.generated.h"

class UMaterialInterface;
class UStaticMeshComponent;
class UTexture2D;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGaiaOnWorldGenerated, AGaiaWorldGenerator*, Generator);

UCLASS(Blueprintable, meta = (DisplayName = "Gaia World Generator"))
class PROJGAIA_API AGaiaWorldGenerator : public AActor
{
	GENERATED_BODY()

public:
	AGaiaWorldGenerator();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|World")
	EGaiaWorldPreset Preset = EGaiaWorldPreset::Archipelago;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|World")
	FGaiaWorldParams Params;

	UPROPERTY(EditAnywhere, Category = "Gaia|World")
	bool bGenerateInEditor = true;

	UPROPERTY(EditAnywhere, Category = "Gaia|Export")
	bool bExportOnGenerate = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering")
	TObjectPtr<UMaterialInterface> TerrainMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering")
	TObjectPtr<UMaterialInterface> WaterMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering", meta = (ClampMin = "1", ClampMax = "4"))
	int32 RenderSubdivision = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering", meta = (ClampMin = "0.0", ClampMax = "0.03"))
	float DetailAmplitude = 0.008f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering", meta = (ClampMin = "0.0", ClampMax = "0.2"))
	float SeabedDepth = 0.07f;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|World")
	FGaiaOnWorldGenerated OnWorldGenerated;

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|World")
	void Generate();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|World")
	void RandomizeSeedAndGenerate();

	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportMaps() const;

	UFUNCTION(BlueprintCallable, Category = "Gaia|World")
	void SetPresetAndSeed(EGaiaWorldPreset NewPreset, int32 NewSeed);

	static FGaiaWorldParams MakePresetParams(EGaiaWorldPreset InPreset, const FGaiaWorldParams& Base);

	bool IsGenerated() const { return GeneratedResolution > 1; }
	int32 GetResolution() const { return GeneratedResolution; }

	bool RaycastGround(const FVector& Origin, const FVector& Direction, FVector& OutPoint, float MaxDistance = 200000.f) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	float GetGroundZ(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	float GetMoistureAt(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	EGaiaBiome GetBiomeAt(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	bool IsWaterAt(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	bool IsInsideWorld(const FVector& WorldLocation, float Margin = 0.f) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	FVector GetWorldCenter() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	float GetHalfSize() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|World")
	float GetSeaLevelZ() const;

	bool FindRandomLocation(FRandomStream& Rng, const TArray<EGaiaBiome>& AllowedBiomes, FVector& OutLocation, int32 MaxTries = 200) const;

	FIntPoint WorldToGrid(const FVector& WorldLocation) const;
	FVector GridToWorld(int32 X, int32 Y) const;

	EGaiaBiome GetBiomeAtGrid(int32 X, int32 Y) const { return VertexBiomes[Index(X, Y)]; }
	float GetMoistureAtGrid(int32 X, int32 Y) const { return Moisture[Index(X, Y)]; }
	float GetHeight01AtGrid(int32 X, int32 Y) const { return FinalHeights01[Index(X, Y)]; }

	void ApplyColorOverlay(const TArray<FLinearColor>& Overlay);

	FString GetDescription() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rendering")
	TObjectPtr<UProceduralMeshComponent> TerrainMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rendering")
	TObjectPtr<UStaticMeshComponent> WaterSurface;

private:
	int32 Index(int32 X, int32 Y) const { return Y * GeneratedResolution + X; }

	void GenerateHeightAndMoisture(const FGaiaWorldParams& P);
	void SolveBiomes(const FGaiaWorldParams& P);
	void BuildMesh(const FGaiaWorldParams& P);

	static EGaiaBiome ClassifyBiome(float Height01, float Moisture01, float SeaLevel);

	float SampleBilinear(const TArray<float>& Grid, float GX, float GY) const;

	float SampleGroundHeight01(float GX, float GY) const;

	FLinearColor ComputeRenderColor(float GX, float GY, float Height01, const FVector& Normal) const;

	void UpdateWaterSurface(const FGaiaWorldParams& P);
	void SetupTerrainMaterial();
	bool HasWaterSurface() const;

	FGaiaWorldParams ActiveParams;
	int32 GeneratedResolution = 0;
	int32 WFCAttemptsUsed = 0;
	bool bWFCSucceeded = false;

	TArray<float> RawHeights01;
	TArray<float> FinalHeights01;
	TArray<float> Moisture;
	TArray<EGaiaBiome> BiomeGrid;
	TArray<EGaiaBiome> VertexBiomes;

	TArray<float> WaterSmooth;
	TArray<float> WaterDepth01;
	FGaiaPerlinNoise DetailNoise{ 1 };
	int32 RenderRes = 0;

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<FLinearColor> BaseColors;
	TArray<FLinearColor> DisplayColors;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> OverlayTexture;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> CollisionMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TerrainMID;
};
