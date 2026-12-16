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
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

AGaiaWorldGenerator::AGaiaWorldGenerator()
{
	PrimaryActorTick.bCanEverTick = false;

	TerrainMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TerrainMesh"));
	RootComponent = TerrainMesh;
	TerrainMesh->bUseAsyncCooking = false; // collision disponible immediatement pour placer les creatures
	TerrainMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	TerrainMesh->SetCastShadow(true);

	WaterSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterSurface"));
	WaterSurface->SetupAttachment(TerrainMesh);
	WaterSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WaterSurface->SetCastShadow(false);
	WaterSurface->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMesh.Succeeded())
	{
		WaterSurface->SetStaticMesh(PlaneMesh.Object);
	}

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
	DetailNoise = FGaiaPerlinNoise(ActiveParams.Seed * 7 + 4241);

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

	// Conserves pour le rendu : rivages doux et profondeur des fonds marins.
	WaterSmooth = WaterMask;
	WaterDepth01.SetNumUninitialized(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		WaterDepth01[i] = FMath::Clamp((P.SeaLevel - RawHeights01[i]) / 0.12f, 0.f, 1.f);
	}
}

namespace
{
	/** Palette secondaire de chaque biome : le bruit de variation melange les deux tons (valeurs sRGB). */
	FLinearColor BiomeAltColor(EGaiaBiome Biome)
	{
		switch (Biome)
		{
		case EGaiaBiome::DeepWater:	return FLinearColor(0.05f, 0.13f, 0.22f);
		case EGaiaBiome::Reef:		return FLinearColor(0.30f, 0.52f, 0.46f);
		case EGaiaBiome::Beach:		return FLinearColor(0.80f, 0.70f, 0.50f);
		case EGaiaBiome::Desert:	return FLinearColor(0.86f, 0.70f, 0.47f);
		case EGaiaBiome::Grassland:	return FLinearColor(0.58f, 0.62f, 0.30f);
		case EGaiaBiome::Forest:	return FLinearColor(0.12f, 0.27f, 0.12f);
		case EGaiaBiome::Swamp:		return FLinearColor(0.20f, 0.27f, 0.19f);
		case EGaiaBiome::Mountain:	return FLinearColor(0.36f, 0.34f, 0.33f);
		case EGaiaBiome::Snow:		return FLinearColor(0.86f, 0.90f, 0.96f);
		default:					return FLinearColor::Black;
		}
	}

	/** Spline de Catmull-Rom 1D. */
	float CatmullRom(float P0, float P1, float P2, float P3, float T)
	{
		const float T2 = T * T, T3 = T2 * T;
		return 0.5f * ((2.f * P1) + (-P0 + P2) * T + (2.f * P0 - 5.f * P1 + 4.f * P2 - P3) * T2 + (-P0 + 3.f * P1 - 3.f * P2 + P3) * T3);
	}

	const FLinearColor RockColor(0.40f, 0.37f, 0.34f);
	const FLinearColor RockDarkColor(0.27f, 0.25f, 0.24f);
	const FLinearColor WetSandColor(0.62f, 0.55f, 0.40f);
	const FLinearColor ShallowSeabedColor(0.55f, 0.62f, 0.48f);
}

float AGaiaWorldGenerator::SampleGroundHeight01(float GX, float GY) const
{
	const int32 Res = GeneratedResolution;
	GX = FMath::Clamp(GX, 0.f, static_cast<float>(Res - 1));
	GY = FMath::Clamp(GY, 0.f, static_cast<float>(Res - 1));
	const int32 X1 = FMath::Min(FMath::FloorToInt(GX), Res - 2);
	const int32 Y1 = FMath::Min(FMath::FloorToInt(GY), Res - 2);
	const float TX = GX - X1, TY = GY - Y1;

	// Bicubique (Catmull-Rom) bornee par les 4 sommets voisins : pas de depassement sous la mer ni de pics parasites.
	auto H = [this, Res](int32 X, int32 Y) { return FinalHeights01[FMath::Clamp(Y, 0, Res - 1) * Res + FMath::Clamp(X, 0, Res - 1)]; };
	float Rows[4];
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 Y = Y1 - 1 + k;
		Rows[k] = CatmullRom(H(X1 - 1, Y), H(X1, Y), H(X1 + 1, Y), H(X1 + 2, Y), TX);
	}
	float Height = CatmullRom(Rows[0], Rows[1], Rows[2], Rows[3], TY);
	const float A = H(X1, Y1), B = H(X1 + 1, Y1), C = H(X1, Y1 + 1), D = H(X1 + 1, Y1 + 1);
	Height = FMath::Clamp(Height, FMath::Min(FMath::Min(A, B), FMath::Min(C, D)), FMath::Max(FMath::Max(A, B), FMath::Max(C, D)));

	// Micro-relief sur les terres seulement, attenue pres de l'eau.
	const float Sea = ActiveParams.SeaLevel;
	const float Land = FMath::SmoothStep(Sea + 0.004f, Sea + 0.05f, Height);
	if (Land > 0.f && DetailAmplitude > 0.f)
	{
		const float Detail = DetailNoise.FBM(GX * 0.22f + 31.f, GY * 0.22f + 17.f, 4, 2.1f, 0.55f);
		Height += Detail * DetailAmplitude * Land;
	}
	return Height;
}

FLinearColor AGaiaWorldGenerator::ComputeRenderColor(float GX, float GY, float Height01, const FVector& Normal) const
{
	const FGaiaWorldParams& P = ActiveParams;
	const int32 G = P.BiomeGridResolution;
	const float GridScale = static_cast<float>(G - 1) / (GeneratedResolution - 1);

	// Biome : melange bilineaire des 4 tuiles WFC voisines ; chaque biome varie entre deux tons selon un bruit.
	const float BX = FMath::Clamp(GX * GridScale, 0.f, static_cast<float>(G - 1));
	const float BY = FMath::Clamp(GY * GridScale, 0.f, static_cast<float>(G - 1));
	const int32 X0 = FMath::FloorToInt(BX), Y0 = FMath::FloorToInt(BY);
	const int32 X1 = FMath::Min(X0 + 1, G - 1), Y1 = FMath::Min(Y0 + 1, G - 1);
	const float TX = BX - X0, TY = BY - Y0;
	const float Var = FMath::Clamp(DetailNoise.FBM(GX * 0.09f + 3.f, GY * 0.09f + 11.f, 3, 2.f, 0.5f) * 1.4f + 0.5f, 0.f, 1.f);
	auto Tone = [Var](EGaiaBiome B) { return FMath::Lerp(GaiaBiome::GetColor(B), BiomeAltColor(B), Var); };
	FLinearColor C = FMath::Lerp(
		FMath::Lerp(Tone(BiomeGrid[Y0 * G + X0]), Tone(BiomeGrid[Y0 * G + X1]), TX),
		FMath::Lerp(Tone(BiomeGrid[Y1 * G + X0]), Tone(BiomeGrid[Y1 * G + X1]), TX), TY);

	const float Sea = P.SeaLevel;
	const float Water = SampleBilinear(WaterSmooth, GX, GY);
	const float Fine = DetailNoise.Noise(GX * 0.7f + 50.f, GY * 0.7f + 50.f); // grain fin [-1,1]

	if (Height01 < Sea + 0.002f && HasWaterSurface())
	{
		// Fonds marins vus a travers l'eau : sable clair pres du rivage, bleu profond au large.
		const float Depth = SampleBilinear(WaterDepth01, GX, GY);
		FLinearColor Bed = FMath::Lerp(ShallowSeabedColor, C, FMath::SmoothStep(0.f, 0.35f, Depth));
		Bed = FMath::Lerp(Bed, BiomeAltColor(EGaiaBiome::DeepWater), FMath::SmoothStep(0.3f, 1.f, Depth));
		return Bed * (1.f + 0.06f * Fine);
	}

	// Rivage : sable mouille le long de l'eau.
	const float Shore = FMath::SmoothStep(0.08f, 0.45f, Water) * (1.f - FMath::SmoothStep(Sea + 0.02f, Sea + 0.06f, Height01));
	C = FMath::Lerp(C, WetSandColor, Shore * 0.8f);

	// Pentes rocheuses : la roche affleure des que la pente depasse ~30 degres.
	const float Rel = FMath::Clamp((Height01 - Sea) / FMath::Max(1.f - Sea, KINDA_SMALL_NUMBER), 0.f, 1.f);
	const float Slope = 1.f - FMath::Clamp(Normal.Z, 0.f, 1.f);
	const float Rock = FMath::SmoothStep(0.10f, 0.26f, Slope + 0.03f * Fine) * (1.f - Shore);
	C = FMath::Lerp(C, FMath::Lerp(RockColor, RockDarkColor, Var), Rock);

	// Neige sur les sommets plats ; sommets plus froids et desatures.
	const float Snow = FMath::SmoothStep(0.80f, 0.90f, Rel + 0.04f * Fine) * (1.f - FMath::SmoothStep(0.18f, 0.32f, Slope));
	C = FMath::Lerp(C, GaiaBiome::GetColor(EGaiaBiome::Snow), Snow);
	const float Grey = (C.R + C.G + C.B) / 3.f;
	C = FMath::Lerp(C, FLinearColor(Grey, Grey, Grey * 1.05f), FMath::SmoothStep(0.5f, 0.85f, Rel) * 0.35f * (1.f - Snow));

	// Grain fin et lumiere d'altitude legere.
	return C * (0.94f + 0.08f * Rel + 0.05f * Fine);
}

bool AGaiaWorldGenerator::HasWaterSurface() const
{
	return WaterSurface && WaterSurface->IsVisible() && WaterMaterial != nullptr;
}

void AGaiaWorldGenerator::UpdateWaterSurface(const FGaiaWorldParams& P)
{
	if (!WaterMaterial)
	{
		WaterMaterial = UGaiaDefaults::LoadIfExists<UMaterialInterface>(UGaiaDefaults::WaterMaterialPath);
	}
	if (!WaterSurface)
	{
		return;
	}
	const bool bVisible = WaterMaterial != nullptr;
	WaterSurface->SetVisibility(bVisible);
	if (!bVisible)
	{
		return;
	}
	// Le plan du moteur mesure 100 x 100 cm : on le dimensionne a la taille du terrain.
	const float Size = (GeneratedResolution - 1) * P.CellSize;
	WaterSurface->SetRelativeLocation(FVector(0.f, 0.f, P.SeaLevel * P.AltitudeScale + 15.f));
	WaterSurface->SetRelativeScale3D(FVector(Size / 100.f, Size / 100.f, 1.f));
	WaterSurface->SetMaterial(0, WaterMaterial);
}

void AGaiaWorldGenerator::BuildMesh(const FGaiaWorldParams& P)
{
	const int32 Res = GeneratedResolution;
	const int32 S = FMath::Clamp(RenderSubdivision, 1, 4);
	RenderRes = (Res - 1) * S + 1;
	const int32 RR = RenderRes;
	const int32 Num = RR * RR;
	const float Half = (Res - 1) * P.CellSize * 0.5f;
	const float Step = P.CellSize / S;

	UpdateWaterSurface(P);
	const bool bWater = HasWaterSurface();

	// 1) Relief affiche : sol lisse + fonds marins creuses sous la surface de l'eau.
	TArray<float> RenderH;
	RenderH.SetNumUninitialized(Num);
	ParallelFor(RR, [&](int32 Y)
	{
		for (int32 X = 0; X < RR; ++X)
		{
			const float GX = static_cast<float>(X) / S;
			const float GY = static_cast<float>(Y) / S;
			float H = SampleGroundHeight01(GX, GY);
			if (bWater)
			{
				const float W = SampleBilinear(WaterSmooth, GX, GY);
				const float D = SampleBilinear(WaterDepth01, GX, GY);
				H -= FMath::SmoothStep(0.f, 1.f, W) * (0.012f + SeabedDepth * D);
			}
			RenderH[Y * RR + X] = H;
		}
	});

	Vertices.SetNumUninitialized(Num);
	Normals.SetNumUninitialized(Num);
	UVs.SetNumUninitialized(Num);
	Tangents.SetNumUninitialized(Num);
	BaseColors.SetNumUninitialized(Res * Res);
	DisplayColors.SetNumUninitialized(Num);

	for (int32 Y = 0; Y < RR; ++Y)
	{
		for (int32 X = 0; X < RR; ++X)
		{
			const int32 i = Y * RR + X;
			Vertices[i] = FVector(X * Step - Half, Y * Step - Half, RenderH[i] * P.AltitudeScale);
			// UV = centre des texels de la grille de simulation : la texture d'overlay tombe pile sur les cellules.
			UVs[i] = FVector2D((static_cast<float>(X) / S + 0.5f) / Res, (static_cast<float>(Y) / S + 0.5f) / Res);
		}
	}

	// 2) Normales par differences centrales.
	for (int32 Y = 0; Y < RR; ++Y)
	{
		for (int32 X = 0; X < RR; ++X)
		{
			const float HL = Vertices[Y * RR + FMath::Max(X - 1, 0)].Z;
			const float HR = Vertices[Y * RR + FMath::Min(X + 1, RR - 1)].Z;
			const float HD = Vertices[FMath::Max(Y - 1, 0) * RR + X].Z;
			const float HU = Vertices[FMath::Min(Y + 1, RR - 1) * RR + X].Z;
			const FVector N = FVector(HL - HR, HD - HU, 2.f * Step).GetSafeNormal();
			Normals[Y * RR + X] = N;
			Tangents[Y * RR + X] = FProcMeshTangent(FVector::CrossProduct(FVector::RightVector, N).GetSafeNormal(), false);
		}
	}

	// 3) Couleurs (sRGB, linearisees par le materiau). Sans plan d'eau, l'eau reste peinte en bleu sur le terrain.
	ParallelFor(RR, [&](int32 Y)
	{
		for (int32 X = 0; X < RR; ++X)
		{
			const int32 i = Y * RR + X;
			const float GX = static_cast<float>(X) / S;
			const float GY = static_cast<float>(Y) / S;
			FLinearColor C = ComputeRenderColor(GX, GY, RenderH[i], Normals[i]);
			if (!bWater)
			{
				const float W = SampleBilinear(WaterSmooth, GX, GY);
				const float D = SampleBilinear(WaterDepth01, GX, GY);
				const FLinearColor Sea = FMath::Lerp(GaiaBiome::GetColor(EGaiaBiome::Reef), GaiaBiome::GetColor(EGaiaBiome::DeepWater), D);
				C = FMath::Lerp(C, Sea, FMath::SmoothStep(0.45f, 0.6f, W));
			}
			C.A = 1.f;
			DisplayColors[i] = C;
		}
	});
	// Couleurs de base a la resolution de simulation (exports, apercu des biomes).
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			BaseColors[Y * Res + X] = DisplayColors[(Y * S) * RR + X * S];
		}
	}

	// 4) Triangles (ordre des sommets choisi pour que la face visible regarde +Z).
	Triangles.Reset((RR - 1) * (RR - 1) * 6);
	for (int32 Y = 0; Y < RR - 1; ++Y)
	{
		for (int32 X = 0; X < RR - 1; ++X)
		{
			const int32 I00 = Y * RR + X;
			const int32 I10 = I00 + 1;
			const int32 I01 = I00 + RR;
			const int32 I11 = I01 + 1;
			Triangles.Append({ I00, I01, I10 });
			Triangles.Append({ I10, I01, I11 });
		}
	}

	TerrainMesh->ClearAllMeshSections();
	TerrainMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, DisplayColors, Tangents, false);

	// 5) Collision du sol en jeu. Dans UE 5.9, la collision "complexe" d'un ProceduralMesh se comporte comme une
	//    coque convexe englobant tout le terrain (le joueur tombait a travers ou flottait au-dessus). On construit
	//    donc nous-memes la collision simple : une colonne convexe par carre de 2 x 2 cellules (8 m), dont le
	//    dessus suit le sol de GetGroundZ (l'eau reste une surface praticable, sans les fonds marins).
	{
		UWorld* World = GetWorld();
		const bool bGameWorld = World && World->IsGameWorld();
		TerrainMesh->SetCollisionEnabled(bGameWorld ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
		if (bGameWorld)
		{
			if (CollisionMesh)
			{
				CollisionMesh->DestroyComponent();
			}
			const float CellHalf = (Res - 1) * P.CellSize * 0.5f;
			TArray<float> GroundZ;
			GroundZ.SetNumUninitialized(Res * Res);
			for (int32 Y = 0; Y < Res; ++Y)
			{
				for (int32 X = 0; X < Res; ++X)
				{
					GroundZ[Y * Res + X] = SampleGroundHeight01(X, Y) * P.AltitudeScale;
				}
			}
			const int32 Patch = 2;
			TArray<TArray<FVector>> Convexes;
			for (int32 PY = 0; PY < Res - 1; PY += Patch)
			{
				for (int32 PX = 0; PX < Res - 1; PX += Patch)
				{
					TArray<FVector>& Hull = Convexes.AddDefaulted_GetRef();
					float MinZ = TNumericLimits<float>::Max();
					for (int32 Y = PY; Y <= FMath::Min(PY + Patch, Res - 1); ++Y)
					{
						for (int32 X = PX; X <= FMath::Min(PX + Patch, Res - 1); ++X)
						{
							const float Z = GroundZ[Y * Res + X];
							Hull.Add(FVector(X * P.CellSize - CellHalf, Y * P.CellSize - CellHalf, Z));
							MinZ = FMath::Min(MinZ, Z);
						}
					}
					// Base de la colonne, 20 m sous le point le plus bas du carre.
					const int32 NumTop = Hull.Num();
					for (int32 k = 0; k < NumTop; ++k)
					{
						Hull.Add(FVector(Hull[k].X, Hull[k].Y, MinZ - 2000.f));
					}
				}
			}
			CollisionMesh = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
			CollisionMesh->bUseAsyncCooking = false;
			CollisionMesh->bUseComplexAsSimpleCollision = false;
			CollisionMesh->SetupAttachment(TerrainMesh);
			CollisionMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			CollisionMesh->SetCastShadow(false);
			CollisionMesh->RegisterComponent();
			// Section invisible sans collision : donne au composant des bornes couvrant le terrain (sans elle, bornes
			// nulles a l'origine et les requetes de trace, donc les clics, ignorent la collision).
			{
				float MinZ = TNumericLimits<float>::Max(), MaxZ = TNumericLimits<float>::Lowest();
				for (const float Z : GroundZ) { MinZ = FMath::Min(MinZ, Z); MaxZ = FMath::Max(MaxZ, Z); }
				const TArray<FVector> BV = { FVector(-CellHalf, -CellHalf, MinZ - 2000.f), FVector(CellHalf, -CellHalf, MinZ - 2000.f),
					FVector(CellHalf, CellHalf, MinZ - 2000.f), FVector(-CellHalf, CellHalf, MaxZ + 100.f) };
				CollisionMesh->CreateMeshSection_LinearColor(0, BV, { 0, 2, 1, 0, 3, 2 }, TArray<FVector>(), TArray<FVector2D>(),
					TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
				CollisionMesh->SetMeshSectionVisible(0, false);
			}
			CollisionMesh->SetCollisionConvexMeshes(Convexes);
		}
	}
	SetupTerrainMaterial();
}

void AGaiaWorldGenerator::ApplyColorOverlay(const TArray<FLinearColor>& Overlay)
{
	// L'overlay passe par une texture lue par M_GaiaTerrain (parametres "Overlay" / "OverlayStrength") :
	// on ne touche ni au mesh ni a sa collision a chaque pas de l'automate.
	const int32 Res = GeneratedResolution;
	if (!IsGenerated() || Overlay.Num() != Res * Res || !OverlayTexture || !OverlayTexture->GetPlatformData())
	{
		return;
	}
	FTexture2DMipMap& Mip = OverlayTexture->GetPlatformData()->Mips[0];
	FColor* Texels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	if (!Texels)
	{
		Mip.BulkData.Unlock();
		return;
	}
	for (int32 i = 0; i < Res * Res; ++i)
	{
		const FLinearColor& O = Overlay[i];
		// Valeurs sRGB ecrites telles quelles : la texture sRGB les linearise comme le materiau linearise les sommets.
		Texels[i] = FColor(
			static_cast<uint8>(FMath::Clamp(O.R, 0.f, 1.f) * 255.f),
			static_cast<uint8>(FMath::Clamp(O.G, 0.f, 1.f) * 255.f),
			static_cast<uint8>(FMath::Clamp(O.B, 0.f, 1.f) * 255.f),
			static_cast<uint8>(FMath::Clamp(O.A, 0.f, 1.f) * 255.f));
	}
	Mip.BulkData.Unlock();
	OverlayTexture->UpdateResource();
}

void AGaiaWorldGenerator::SetupTerrainMaterial()
{
	// Le materiau terrain du projet remplace aussi l'ancien materiau "couleur de sommet" encore reference par
	// les niveaux sauvegardes avant la refonte (il n'a ni grain ni overlay de flore).
	if (!TerrainMaterial || TerrainMaterial->GetPathName().StartsWith(TEXT("/Engine/"))
		|| TerrainMaterial->GetPathName() == UGaiaDefaults::VertexColorMaterialPath)
	{
		if (UMaterialInterface* ProjectMaterial = UGaiaDefaults::LoadIfExists<UMaterialInterface>(UGaiaDefaults::TerrainMaterialPath))
		{
			TerrainMaterial = ProjectMaterial;
		}
	}
	if (!TerrainMaterial)
	{
		return;
	}
	TerrainMesh->SetMaterial(0, TerrainMaterial);

	// Texture d'overlay a la resolution de la simulation, transparente au depart (seulement en jeu).
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	const int32 Res = GeneratedResolution;
	if (!OverlayTexture || OverlayTexture->GetSizeX() != Res)
	{
		OverlayTexture = UTexture2D::CreateTransient(Res, Res, PF_B8G8R8A8, TEXT("GaiaBiomassOverlay"));
		if (!OverlayTexture)
		{
			return;
		}
		OverlayTexture->SRGB = true;
		OverlayTexture->Filter = TF_Bilinear;
		OverlayTexture->AddressX = TA_Clamp;
		OverlayTexture->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = OverlayTexture->GetPlatformData()->Mips[0];
		void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memzero(Data, Res * Res * sizeof(FColor));
		Mip.BulkData.Unlock();
		OverlayTexture->UpdateResource();
	}
	TerrainMID = UMaterialInstanceDynamic::Create(TerrainMaterial, this);
	TerrainMID->SetTextureParameterValue(TEXT("Overlay"), OverlayTexture);
	TerrainMID->SetScalarParameterValue(TEXT("OverlayStrength"), 1.f);
	TerrainMesh->SetMaterial(0, TerrainMID);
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
	// Calcule depuis la grille de simulation : le maillage affiche est plus fin (RenderSubdivision), ses
	// sommets ne correspondent pas aux cases.
	const float Half = (GeneratedResolution - 1) * ActiveParams.CellSize * 0.5f;
	const FVector Local(X * ActiveParams.CellSize - Half, Y * ActiveParams.CellSize - Half, SampleGroundHeight01(X, Y) * ActiveParams.AltitudeScale);
	return GetActorTransform().TransformPosition(Local);
}

bool AGaiaWorldGenerator::RaycastGround(const FVector& Origin, const FVector& Direction, FVector& OutPoint, float MaxDistance) const
{
	if (!IsGenerated()) { return false; }
	const FVector Dir = Direction.GetSafeNormal();
	// Marche le long du rayon (pas d'un tiers de cellule) puis affine par dichotomie au passage sous le sol.
	const float Step = ActiveParams.CellSize / 3.f;
	float PrevT = 0.f;
	for (float T = Step; T <= MaxDistance; T += Step)
	{
		const FVector P = Origin + Dir * T;
		if (!IsInsideWorld(P))
		{
			// Hors carte : on continue tant que le rayon peut encore y entrer.
			PrevT = T;
			continue;
		}
		if (P.Z <= GetGroundZ(P))
		{
			float A = PrevT, B = T;
			for (int32 i = 0; i < 12; ++i)
			{
				const float M = 0.5f * (A + B);
				const FVector PM = Origin + Dir * M;
				(PM.Z <= GetGroundZ(PM) ? B : A) = M;
			}
			OutPoint = Origin + Dir * B;
			OutPoint.Z = GetGroundZ(OutPoint);
			return true;
		}
		PrevT = T;
	}
	return false;
}

float AGaiaWorldGenerator::GetGroundZ(const FVector& WorldLocation) const
{
	if (!IsGenerated()) { return GetActorLocation().Z; }
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation);
	const float Half = (GeneratedResolution - 1) * ActiveParams.CellSize * 0.5f;
	const float GX = (Local.X + Half) / ActiveParams.CellSize;
	const float GY = (Local.Y + Half) / ActiveParams.CellSize;
	const float H01 = SampleGroundHeight01(GX, GY);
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
