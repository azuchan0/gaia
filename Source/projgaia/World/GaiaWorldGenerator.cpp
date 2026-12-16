// Projet GAIA - Partie 1 : implementation du generateur de monde.
#include "World/GaiaWorldGenerator.h"

#include "World/GaiaNoise.h"
#include "World/GaiaWFC.h"
#include "Core/GaiaExport.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Core/GaiaDefaults.h"

AGaiaWorldGenerator::AGaiaWorldGenerator()
{
	PrimaryActorTick.bCanEverTick = false;

	TerrainMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainMesh"));
	RootComponent = TerrainMesh;
	TerrainMesh->bUseAsyncCooking = false; // collision disponible immediatement pour placer les creatures
	TerrainMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	TerrainMesh->SetCastShadow(true);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> VertexColorMat(TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
	if (VertexColorMat.Succeeded())
	{
		TerrainMaterial = VertexColorMat.Object;
	}
}

void AGaiaWorldGenerator::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UWorld* World = GetWorld();
	if (bGenerateInEditor && World && !World->IsGameWorld())
	{
		Generate();
	}
}

// ------------------------------------------------------------------------------------------------
// Presets
// ------------------------------------------------------------------------------------------------

FGaiaWorldParams AGaiaWorldGenerator::MakePresetParams(EGaiaWorldPreset InPreset, const FGaiaWorldParams& Base)
{
	FGaiaWorldParams P = Base;
	switch (InPreset)
	{
	case EGaiaWorldPreset::Archipelago:
		// Beaucoup d'eau, iles morcelees et humides : recifs et mangroves.
		P.NoiseScale = 3.6f; P.Roughness = 0.52f; P.SeaLevel = 0.48f; P.IslandFalloff = 0.85f;
		P.Humidity = 0.68f; P.AltitudeScale = 5000.f; P.DomainWarp = 0.5f;
		break;
	case EGaiaWorldPreset::Pangaea:
		// Un grand continent tempere : prairies, forets, quelques sommets.
		P.NoiseScale = 1.8f; P.Roughness = 0.48f; P.SeaLevel = 0.30f; P.IslandFalloff = 0.55f;
		P.Humidity = 0.5f; P.AltitudeScale = 6500.f; P.DomainWarp = 0.3f;
		break;
	case EGaiaWorldPreset::AridHighlands:
		// Relief tres accidente et sec : deserts, montagnes, neiges.
		P.NoiseScale = 2.4f; P.Roughness = 0.6f; P.SeaLevel = 0.2f; P.IslandFalloff = 0.3f;
		P.Humidity = 0.22f; P.AltitudeScale = 9500.f; P.DomainWarp = 0.6f;
		break;
	case EGaiaWorldPreset::Wetlands:
		// Terres basses detrempees : marais, champignons, faible relief.
		P.NoiseScale = 2.8f; P.Roughness = 0.42f; P.SeaLevel = 0.36f; P.IslandFalloff = 0.5f;
		P.Humidity = 0.92f; P.AltitudeScale = 2800.f; P.DomainWarp = 0.8f;
		break;
	default:
		break;
	}
	return P;
}

void AGaiaWorldGenerator::SetPresetAndSeed(EGaiaWorldPreset NewPreset, int32 NewSeed)
{
	Preset = NewPreset;
	Params.Seed = NewSeed;
	Generate();
}

void AGaiaWorldGenerator::RandomizeSeedAndGenerate()
{
	Params.Seed = FMath::Rand();
	Generate();
}

// ------------------------------------------------------------------------------------------------
// Generation
// ------------------------------------------------------------------------------------------------

void AGaiaWorldGenerator::Generate()
{
	const double StartTime = FPlatformTime::Seconds();

	ActiveParams = (Preset == EGaiaWorldPreset::Custom) ? Params : MakePresetParams(Preset, Params);
	ActiveParams.Resolution = FMath::Clamp(ActiveParams.Resolution, 32, 256);
	ActiveParams.BiomeGridResolution = FMath::Clamp(ActiveParams.BiomeGridResolution, 8, 96);
	GeneratedResolution = ActiveParams.Resolution;

	GenerateHeightAndMoisture(ActiveParams);
	SolveBiomes(ActiveParams);
	BuildMesh(ActiveParams);

	UE_LOG(LogTemp, Log, TEXT("[GAIA] Monde genere (%s, seed %d) en %.0f ms - WFC %s en %d essai(s)"),
		*GaiaBiome::GetPresetName(Preset), ActiveParams.Seed, (FPlatformTime::Seconds() - StartTime) * 1000.0,
		bWFCSucceeded ? TEXT("resolu") : TEXT("en repli"), WFCAttemptsUsed);

	UWorld* World = GetWorld();
	if (World && World->IsGameWorld())
	{
		if (UGaiaEcosystemSubsystem* Eco = World->GetSubsystem<UGaiaEcosystemSubsystem>())
		{
			Eco->SetWorldGenerator(this);
		}
		if (bExportOnGenerate)
		{
			ExportMaps();
		}
	}
	OnWorldGenerated.Broadcast(this);
}

void AGaiaWorldGenerator::GenerateHeightAndMoisture(const FGaiaWorldParams& P)
{
	const int32 Res = P.Resolution;
	const int32 Num = Res * Res;
	RawHeights01.SetNumUninitialized(Num);
	Moisture.SetNumUninitialized(Num);

	// Trois bruits independants derives de la meme graine.
	const FGaiaPerlinNoise HeightNoise(P.Seed);
	const FGaiaPerlinNoise MoistureNoise(P.Seed * 31 + 7919);
	const FGaiaPerlinNoise WarpNoise(P.Seed * 17 + 104729);

	float MinH = TNumericLimits<float>::Max();
	float MaxH = TNumericLimits<float>::Lowest();

	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const float U = static_cast<float>(X) / (Res - 1);
			const float V = static_cast<float>(Y) / (Res - 1);
			const float NX = U * P.NoiseScale;
			const float NY = V * P.NoiseScale;

			// Distorsion de domaine : on decale les coordonnees par un autre bruit.
			const float WX = P.DomainWarp * WarpNoise.FBM(NX + 5.2f, NY + 1.3f, 3, 2.f, 0.5f);
			const float WY = P.DomainWarp * WarpNoise.FBM(NX + 9.7f, NY + 2.8f, 3, 2.f, 0.5f);

			// fBm de base + un peu de bruit "ridged" pour dessiner des cretes montagneuses.
			// Le fBm normalise reste proche de [-0.4, 0.4] : on l'amplifie pour garder du contraste face a l'effet ile.
			float H = HeightNoise.FBM(NX + WX, NY + WY, P.Octaves, P.Lacunarity, P.Roughness) * 1.1f + 0.5f;
			const float Ridge = HeightNoise.Ridged(NX * 0.7f + 40.f, NY * 0.7f + 40.f, FMath::Max(1, P.Octaves - 2), P.Lacunarity, P.Roughness);
			H = H * 0.8f + Ridge * 0.2f * H * 2.f;

			// Effet ile : distance radiale au centre, attenuation progressive vers les bords.
			const float DX = U - 0.5f;
			const float DY = V - 0.5f;
			const float Dist = FMath::Sqrt(DX * DX + DY * DY) * 2.f; // 0 au centre, ~1.41 aux coins
			H -= P.IslandFalloff * FMath::SmoothStep(0.45f, 1.15f, Dist) * 0.6f;

			RawHeights01[Y * Res + X] = H;
			MinH = FMath::Min(MinH, H);
			MaxH = FMath::Max(MaxH, H);

			// Humidite : bruit propre + biais global + les basses terres sont plus humides.
			const float M = MoistureNoise.FBM(NX * 1.3f + 100.f, NY * 1.3f + 100.f, 4, 2.f, 0.5f) * 0.5f + 0.5f;
			Moisture[Y * Res + X] = M;
		}
	}

	// Normalisation de l'altitude dans [0,1] : le niveau de la mer garde le meme sens quel que soit le bruit.
	const float Range = FMath::Max(MaxH - MinH, KINDA_SMALL_NUMBER);
	for (int32 i = 0; i < Num; ++i)
	{
		RawHeights01[i] = (RawHeights01[i] - MinH) / Range;
		// Courbe d'altitude : au-dessus de la mer, on creuse le profil pour que les sommets restent rares.
		if (RawHeights01[i] > P.SeaLevel)
		{
			const float Rel = (RawHeights01[i] - P.SeaLevel) / FMath::Max(1.f - P.SeaLevel, KINDA_SMALL_NUMBER);
			RawHeights01[i] = P.SeaLevel + FMath::Pow(Rel, 1.6f) * (1.f - P.SeaLevel);
		}
		const float LowlandBonus = (1.f - RawHeights01[i]) * 0.2f - 0.1f;
		Moisture[i] = FMath::Clamp(Moisture[i] + (P.Humidity - 0.5f) * 0.9f + LowlandBonus, 0.f, 1.f);
	}
}

EGaiaBiome AGaiaWorldGenerator::ClassifyBiome(float H, float M, float Sea)
{
	if (H < Sea - 0.07f) { return EGaiaBiome::DeepWater; }
	if (H < Sea) { return EGaiaBiome::Reef; }

	const float Rel = (H - Sea) / FMath::Max(1.f - Sea, KINDA_SMALL_NUMBER); // altitude relative au-dessus de la mer
	if (Rel < 0.04f) { return EGaiaBiome::Beach; }
	if (Rel > 0.9f) { return EGaiaBiome::Snow; }
	if (Rel > 0.7f) { return M > 0.8f ? EGaiaBiome::Forest : EGaiaBiome::Mountain; }
	if (M < 0.3f) { return EGaiaBiome::Desert; }
	if (M < 0.52f) { return EGaiaBiome::Grassland; }
	if (M < 0.78f || Rel > 0.25f) { return EGaiaBiome::Forest; }
	return EGaiaBiome::Swamp;
}

float AGaiaWorldGenerator::SampleBilinear(const TArray<float>& Grid, float GX, float GY) const
{
	const int32 Res = GeneratedResolution;
	GX = FMath::Clamp(GX, 0.f, static_cast<float>(Res - 1));
	GY = FMath::Clamp(GY, 0.f, static_cast<float>(Res - 1));
	const int32 X0 = FMath::FloorToInt(GX);
	const int32 Y0 = FMath::FloorToInt(GY);
	const int32 X1 = FMath::Min(X0 + 1, Res - 1);
	const int32 Y1 = FMath::Min(Y0 + 1, Res - 1);
	const float TX = GX - X0;
	const float TY = GY - Y0;
	const float A = FMath::Lerp(Grid[Y0 * Res + X0], Grid[Y0 * Res + X1], TX);
	const float B = FMath::Lerp(Grid[Y1 * Res + X0], Grid[Y1 * Res + X1], TX);
	return FMath::Lerp(A, B, TY);
}

void AGaiaWorldGenerator::SolveBiomes(const FGaiaWorldParams& P)
{
	const int32 G = P.BiomeGridResolution;
	const int32 NB = FGaiaWFC::NumBiomes;
	const float Scale = static_cast<float>(GeneratedResolution - 1) / (G - 1);

	static const FGaiaWFC Solver; // les regles d'adjacence sont constantes

	// A priori de chaque cellule : fort pour le biome "ideal", moyen pour ses voisins compatibles, faible sinon.
	TArray<float> Priors;
	Priors.SetNumUninitialized(G * G * NB);
	TArray<EGaiaBiome> Ideal;
	Ideal.SetNumUninitialized(G * G);
	for (int32 Y = 0; Y < G; ++Y)
	{
		for (int32 X = 0; X < G; ++X)
		{
			const float H = SampleBilinear(RawHeights01, X * Scale, Y * Scale);
			const float M = SampleBilinear(Moisture, X * Scale, Y * Scale);
			const EGaiaBiome Best = ClassifyBiome(H, M, P.SeaLevel);
			Ideal[Y * G + X] = Best;
			for (int32 b = 0; b < NB; ++b)
			{
				const EGaiaBiome Biome = static_cast<EGaiaBiome>(b);
				float W = 0.002f;
				if (Biome == Best) { W = 1.f; }
				else if (Solver.AreCompatible(Best, Biome)) { W = 0.06f; }
				Priors[(Y * G + X) * NB + b] = W;
			}
		}
	}

	bWFCSucceeded = Solver.Solve(G, G, Priors, P.Seed, P.WFCMaxAttempts, BiomeGrid, WFCAttemptsUsed);
	if (!bWFCSucceeded)
	{
		// Repli robuste : classification directe (le monde reste jouable).
		UE_LOG(LogTemp, Warning, TEXT("[GAIA] WFC sans solution apres %d essais : repli sur la classification directe."), WFCAttemptsUsed);
		BiomeGrid = Ideal;
	}

	// Biome de chaque sommet = tuile WFC la plus proche.
	const int32 Res = GeneratedResolution;
	VertexBiomes.SetNumUninitialized(Res * Res);
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const int32 GX = FMath::Clamp(FMath::RoundToInt(X / Scale), 0, G - 1);
			const int32 GY = FMath::Clamp(FMath::RoundToInt(Y / Scale), 0, G - 1);
			VertexBiomes[Y * Res + X] = BiomeGrid[GY * G + GX];
		}
	}

	// Masques lisses des biomes bas : les tuiles WFC sont carrees, un ecretage direct creuserait des fosses
	// carrees. On floute les masques (filtre boite separable, rayon = une tuile) et on interpole les altitudes.
	TArray<float> LowMask, WaterMask;
	LowMask.SetNumZeroed(Res * Res);
	WaterMask.SetNumZeroed(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		const EGaiaBiome B = VertexBiomes[i];
		WaterMask[i] = GaiaBiome::IsWater(B) ? 1.f : 0.f;
		LowMask[i] = (B == EGaiaBiome::Beach || B == EGaiaBiome::Swamp) ? 1.f : 0.f;
	}
	const int32 BlurRadius = FMath::Max(1, FMath::RoundToInt(Scale));
	auto BoxBlur = [Res, BlurRadius](TArray<float>& Data)
	{
		TArray<float> Tmp;
		Tmp.SetNumZeroed(Data.Num());
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const bool bHorizontal = Pass == 0;
			const TArray<float>& Src = bHorizontal ? Data : Tmp;
			TArray<float>& Dst = bHorizontal ? Tmp : Data;
			TArray<float> Copy = Src;
			for (int32 Y = 0; Y < Res; ++Y)
			{
				for (int32 X = 0; X < Res; ++X)
				{
					float Sum = 0.f;
					int32 Count = 0;
					for (int32 K = -BlurRadius; K <= BlurRadius; ++K)
					{
						const int32 SX = bHorizontal ? FMath::Clamp(X + K, 0, Res - 1) : X;
						const int32 SY = bHorizontal ? Y : FMath::Clamp(Y + K, 0, Res - 1);
						Sum += Copy[SY * Res + SX];
						++Count;
					}
					Dst[Y * Res + X] = Sum / Count;
				}
			}
		}
	};
	BoxBlur(LowMask);
	BoxBlur(WaterMask);

	// Altitude finale : l'eau est une surface plane au niveau de la mer ; les terres descendent en pente douce
	// vers l'eau et vers les plages / marais voisins.
	FinalHeights01.SetNumUninitialized(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		float H = RawHeights01[i];
		if (GaiaBiome::IsWater(VertexBiomes[i]))
		{
			H = P.SeaLevel;
		}
		else
		{
			H = FMath::Max(H, P.SeaLevel + 0.006f);
			H = FMath::Lerp(H, FMath::Min(H, P.SeaLevel + 0.035f), FMath::SmoothStep(0.f, 1.f, LowMask[i]));
			H = FMath::Lerp(H, P.SeaLevel + 0.006f, FMath::SmoothStep(0.f, 1.f, WaterMask[i]) * 0.9f);
		}
		FinalHeights01[i] = H;
	}
}

void AGaiaWorldGenerator::BuildMesh(const FGaiaWorldParams& P)
{
	const int32 Res = GeneratedResolution;
	const int32 Num = Res * Res;
	const float Half = (Res - 1) * P.CellSize * 0.5f;
	const int32 G = P.BiomeGridResolution;
	const float GridScale = static_cast<float>(G - 1) / (Res - 1);

	Vertices.SetNumUninitialized(Num);
	Normals.SetNumUninitialized(Num);
	UVs.SetNumUninitialized(Num);
	Tangents.SetNumUninitialized(Num);
	BaseColors.SetNumUninitialized(Num);

	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const int32 i = Y * Res + X;
			Vertices[i] = FVector(X * P.CellSize - Half, Y * P.CellSize - Half, FinalHeights01[i] * P.AltitudeScale);
			UVs[i] = FVector2D(static_cast<float>(X) / (Res - 1), static_cast<float>(Y) / (Res - 1));

			// Couleur = melange bilineaire des 4 tuiles de biome voisines (transitions douces).
			const float GX = X * GridScale;
			const float GY = Y * GridScale;
			const int32 X0 = FMath::FloorToInt(GX), Y0 = FMath::FloorToInt(GY);
			const int32 X1 = FMath::Min(X0 + 1, G - 1), Y1 = FMath::Min(Y0 + 1, G - 1);
			const float TX = GX - X0, TY = GY - Y0;
			const FLinearColor C = FMath::Lerp(
				FMath::Lerp(GaiaBiome::GetColor(BiomeGrid[Y0 * G + X0]), GaiaBiome::GetColor(BiomeGrid[Y0 * G + X1]), TX),
				FMath::Lerp(GaiaBiome::GetColor(BiomeGrid[Y1 * G + X0]), GaiaBiome::GetColor(BiomeGrid[Y1 * G + X1]), TX), TY);

			// Ombrage par l'altitude : eau plus sombre en profondeur, terres plus claires en hauteur.
			float Shade = 1.f;
			if (GaiaBiome::IsWater(VertexBiomes[i]))
			{
				Shade = FMath::Lerp(0.55f, 1.15f, FMath::Clamp(RawHeights01[i] / FMath::Max(P.SeaLevel, 0.01f), 0.f, 1.f));
			}
			else
			{
				Shade = FMath::Lerp(0.85f, 1.15f, FinalHeights01[i]);
			}
			BaseColors[i] = FLinearColor(C.R * Shade, C.G * Shade, C.B * Shade, 1.f);
		}
	}

	// Normales par differences centrales.
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const float HL = Vertices[Y * Res + FMath::Max(X - 1, 0)].Z;
			const float HR = Vertices[Y * Res + FMath::Min(X + 1, Res - 1)].Z;
			const float HD = Vertices[FMath::Max(Y - 1, 0) * Res + X].Z;
			const float HU = Vertices[FMath::Min(Y + 1, Res - 1) * Res + X].Z;
			const FVector N = FVector(HL - HR, HD - HU, 2.f * P.CellSize).GetSafeNormal();
			Normals[Y * Res + X] = N;
			Tangents[Y * Res + X] = FProcMeshTangent(FVector::CrossProduct(FVector::RightVector, N).GetSafeNormal(), false);
		}
	}

	// Triangles (ordre des sommets choisi pour que la face visible regarde +Z).
	Triangles.Reset((Res - 1) * (Res - 1) * 6);
	for (int32 Y = 0; Y < Res - 1; ++Y)
	{
		for (int32 X = 0; X < Res - 1; ++X)
		{
			const int32 I00 = Y * Res + X;
			const int32 I10 = I00 + 1;
			const int32 I01 = I00 + Res;
			const int32 I11 = I01 + 1;
			Triangles.Append({ I00, I01, I10 });
			Triangles.Append({ I10, I01, I11 });
		}
	}

	DisplayColors = BaseColors;
	TerrainMesh->ClearAllMeshSections();
	TerrainMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, DisplayColors, Tangents, true);
	if (!TerrainMaterial || TerrainMaterial->GetPathName().StartsWith(TEXT("/Engine/")))
	{
		if (UMaterialInterface* ProjectMaterial = UGaiaDefaults::LoadIfExists<UMaterialInterface>(UGaiaDefaults::TerrainMaterialPath))
		{
			TerrainMaterial = ProjectMaterial;
		}
	}
	if (TerrainMaterial)
	{
		TerrainMesh->SetMaterial(0, TerrainMaterial);
	}
}

void AGaiaWorldGenerator::ApplyColorOverlay(const TArray<FLinearColor>& Overlay)
{
	if (!IsGenerated() || Overlay.Num() != BaseColors.Num())
	{
		return;
	}
	for (int32 i = 0; i < BaseColors.Num(); ++i)
	{
		const FLinearColor& O = Overlay[i];
		DisplayColors[i] = FMath::Lerp(BaseColors[i], FLinearColor(O.R, O.G, O.B, 1.f), FMath::Clamp(O.A, 0.f, 1.f));
	}
	TerrainMesh->UpdateMeshSection_LinearColor(0, Vertices, Normals, UVs, DisplayColors, Tangents);
}

// ------------------------------------------------------------------------------------------------
// Requetes
// ------------------------------------------------------------------------------------------------

FIntPoint AGaiaWorldGenerator::WorldToGrid(const FVector& WorldLocation) const
{
	if (!IsGenerated()) { return FIntPoint::ZeroValue; }
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float Half = (GeneratedResolution - 1) * ActiveParams.CellSize * 0.5f;
	const int32 X = FMath::Clamp(FMath::RoundToInt((Local.X + Half) / ActiveParams.CellSize), 0, GeneratedResolution - 1);
	const int32 Y = FMath::Clamp(FMath::RoundToInt((Local.Y + Half) / ActiveParams.CellSize), 0, GeneratedResolution - 1);
	return FIntPoint(X, Y);
}

FVector AGaiaWorldGenerator::GridToWorld(int32 X, int32 Y) const
{
	if (!IsGenerated()) { return GetActorLocation(); }
	X = FMath::Clamp(X, 0, GeneratedResolution - 1);
	Y = FMath::Clamp(Y, 0, GeneratedResolution - 1);
	return GetActorTransform().TransformPosition(Vertices[Index(X, Y)]);
}

float AGaiaWorldGenerator::GetGroundZ(const FVector& WorldLocation) const
{
	if (!IsGenerated()) { return GetActorLocation().Z; }
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float Half = (GeneratedResolution - 1) * ActiveParams.CellSize * 0.5f;
	const float GX = (Local.X + Half) / ActiveParams.CellSize;
	const float GY = (Local.Y + Half) / ActiveParams.CellSize;
	const float H01 = SampleBilinear(FinalHeights01, GX, GY);
	return GetActorTransform().TransformPosition(FVector(Local.X, Local.Y, H01 * ActiveParams.AltitudeScale)).Z;
}

float AGaiaWorldGenerator::GetMoistureAt(const FVector& WorldLocation) const
{
	if (!IsGenerated()) { return 0.5f; }
	const FIntPoint G = WorldToGrid(WorldLocation);
	return Moisture[Index(G.X, G.Y)];
}

EGaiaBiome AGaiaWorldGenerator::GetBiomeAt(const FVector& WorldLocation) const
{
	if (!IsGenerated()) { return EGaiaBiome::Grassland; }
	const FIntPoint G = WorldToGrid(WorldLocation);
	return VertexBiomes[Index(G.X, G.Y)];
}

bool AGaiaWorldGenerator::IsWaterAt(const FVector& WorldLocation) const
{
	return GaiaBiome::IsWater(GetBiomeAt(WorldLocation));
}

bool AGaiaWorldGenerator::IsInsideWorld(const FVector& WorldLocation, float Margin) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float Half = GetHalfSize() - Margin;
	return FMath::Abs(Local.X) <= Half && FMath::Abs(Local.Y) <= Half;
}

FVector AGaiaWorldGenerator::GetWorldCenter() const
{
	return GetActorLocation();
}

float AGaiaWorldGenerator::GetHalfSize() const
{
	return FMath::Max(GeneratedResolution - 1, 1) * ActiveParams.CellSize * 0.5f;
}

float AGaiaWorldGenerator::GetSeaLevelZ() const
{
	return GetActorLocation().Z + ActiveParams.SeaLevel * ActiveParams.AltitudeScale;
}

bool AGaiaWorldGenerator::FindRandomLocation(FRandomStream& Rng, const TArray<EGaiaBiome>& AllowedBiomes, FVector& OutLocation, int32 MaxTries) const
{
	if (!IsGenerated()) { return false; }
	for (int32 Try = 0; Try < MaxTries; ++Try)
	{
		const int32 X = Rng.RandRange(4, GeneratedResolution - 5);
		const int32 Y = Rng.RandRange(4, GeneratedResolution - 5);
		const EGaiaBiome B = VertexBiomes[Index(X, Y)];
		const bool bAllowed = AllowedBiomes.Num() > 0 ? AllowedBiomes.Contains(B) : !GaiaBiome::IsWater(B);
		if (bAllowed)
		{
			OutLocation = GridToWorld(X, Y);
			return true;
		}
	}
	return false;
}

FString AGaiaWorldGenerator::GetDescription() const
{
	return FString::Printf(TEXT("%s  |  seed %d  |  WFC %s"), *GaiaBiome::GetPresetName(Preset), ActiveParams.Seed,
		bWFCSucceeded ? TEXT("OK") : TEXT("repli"));
}

// ------------------------------------------------------------------------------------------------
// Export (interoperabilite avec la partie 2 et import Landscape)
// ------------------------------------------------------------------------------------------------

void AGaiaWorldGenerator::ExportMaps() const
{
	if (!IsGenerated()) { return; }

	const int32 Res = GeneratedResolution;
	const FString Dir = GaiaExport::GetExportRoot() / FString::Printf(TEXT("World_%s_%d"),
		*GaiaBiome::GetPresetName(Preset).Replace(TEXT(" "), TEXT("_")), ActiveParams.Seed);
	IFileManager::Get().MakeDirectory(*Dir, true);

	// 1) Heightmap 16 bits (importable telle quelle dans un Landscape).
	TArray<uint16> Height16;
	Height16.SetNumUninitialized(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		Height16[i] = static_cast<uint16>(FMath::Clamp(FinalHeights01[i], 0.f, 1.f) * 65535.f);
	}
	GaiaExport::SaveGray16(Dir / TEXT("heightmap_16bit.png"), Res, Res, Height16);

	// 2) Humidite 8 bits.
	TArray<uint8> Moist8;
	Moist8.SetNumUninitialized(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		Moist8[i] = static_cast<uint8>(Moisture[i] * 255.f);
	}
	GaiaExport::SaveGray8(Dir / TEXT("moisture.png"), Res, Res, Moist8);

	// 3) Masque RGB pour un Landscape Material a 3 couches : R = sable/desert, G = vegetation, B = roche/neige.
	TArray<FColor> Mask, Preview;
	Mask.SetNumUninitialized(Res * Res);
	Preview.SetNumUninitialized(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		const EGaiaBiome B = VertexBiomes[i];
		const bool bSand = B == EGaiaBiome::Beach || B == EGaiaBiome::Desert;
		const bool bVeg = B == EGaiaBiome::Grassland || B == EGaiaBiome::Forest || B == EGaiaBiome::Swamp;
		const bool bRock = B == EGaiaBiome::Mountain || B == EGaiaBiome::Snow;
		Mask[i] = FColor(bSand ? 255 : 0, bVeg ? 255 : 0, bRock ? 255 : 0, 255);
		Preview[i] = BaseColors[i].ToFColor(true);
	}
	GaiaExport::SaveColor(Dir / TEXT("biome_mask_rgb.png"), Res, Res, Mask);
	GaiaExport::SaveColor(Dir / TEXT("biome_preview.png"), Res, Res, Preview);

	// 4) Grilles CSV (index de biome par sommet + grille WFC brute).
	GaiaExport::SaveCSV(Dir / TEXT("biomes_per_vertex.csv"), Res, Res, [this, Res](int32 X, int32 Y)
	{
		return FString::FromInt(static_cast<int32>(VertexBiomes[Y * Res + X]));
	});
	const int32 G = ActiveParams.BiomeGridResolution;
	GaiaExport::SaveCSV(Dir / TEXT("biomes_wfc_grid.csv"), G, G, [this, G](int32 X, int32 Y)
	{
		return FString::FromInt(static_cast<int32>(BiomeGrid[Y * G + X]));
	});

	// 5) Parametres (reproductibilite) + aide a l'import Landscape.
	FString Txt;
	Txt += FString::Printf(TEXT("Preset=%s\nSeed=%d\nResolution=%d\nCellSize=%.1f\nNoiseScale=%.3f\nRoughness=%.3f\nOctaves=%d\nLacunarity=%.3f\nDomainWarp=%.3f\n"),
		*GaiaBiome::GetPresetName(Preset), ActiveParams.Seed, Res, ActiveParams.CellSize, ActiveParams.NoiseScale,
		ActiveParams.Roughness, ActiveParams.Octaves, ActiveParams.Lacunarity, ActiveParams.DomainWarp);
	Txt += FString::Printf(TEXT("AltitudeScale=%.1f\nSeaLevel=%.3f\nIslandFalloff=%.3f\nHumidity=%.3f\nBiomeGridResolution=%d\nWFC=%s (%d essais)\n\n"),
		ActiveParams.AltitudeScale, ActiveParams.SeaLevel, ActiveParams.IslandFalloff, ActiveParams.Humidity,
		G, bWFCSucceeded ? TEXT("resolu") : TEXT("repli"), WFCAttemptsUsed);
	Txt += TEXT("Index des biomes : 0 Ocean, 1 Recif, 2 Plage, 3 Desert, 4 Prairie, 5 Foret, 6 Marais, 7 Montagne, 8 Neige\n");
	Txt += FString::Printf(TEXT("Import Landscape : Scale X/Y = %.1f, Scale Z = %.2f (heightmap_16bit.png)\n"),
		ActiveParams.CellSize, ActiveParams.AltitudeScale / 512.f);
	FFileHelper::SaveStringToFile(Txt, *(Dir / TEXT("params.txt")));
}
