// Projet GAIA - Partie 2 : implementation des automates cellulaires et de la gestion des plantes.
#include "Flora/GaiaFloraManager.h"

#include "Async/ParallelFor.h"
#include "Core/GaiaDefaults.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Core/GaiaExport.h"
#include "Flora/GaiaPlant.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Flora/GaiaLSystem.h"
#include "Misc/FileHelper.h"
#include "World/GaiaWorldGenerator.h"

AGaiaFloraManager::AGaiaFloraManager()
{
	PrimaryActorTick.bCanEverTick = true;
	Species = UGaiaDefaults::MakeDefaultPlantSpecies();
	PlantClass = AGaiaPlant::StaticClass();

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> VertexColorMat(TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
	if (VertexColorMat.Succeeded())
	{
		PlantMaterial = VertexColorMat.Object;
	}
}

void AGaiaFloraManager::BeginPlay()
{
	Super::BeginPlay();
	// Materiau du projet (cree par Tools/unreal_setup_assets.py) s'il existe, sinon materiau de debug du moteur.
	if (UMaterialInterface* ProjectMaterial = UGaiaDefaults::LoadIfExists<UMaterialInterface>(UGaiaDefaults::VertexColorMaterialPath))
	{
		if (!PlantMaterial || PlantMaterial->GetPathName().StartsWith(TEXT("/Engine/")))
		{
			PlantMaterial = ProjectMaterial;
		}
	}
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->SetFloraManager(this);
	}
}

void AGaiaFloraManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Res > 0)
	{
		ExportBiomassMap(); // trace finale de la session
	}
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------------------------------------------
// Initialisation
// ------------------------------------------------------------------------------------------------

void AGaiaFloraManager::BuildKernel()
{
	// Noyau annulaire lisse de Lenia : K(r) = exp(4 - 1 / (r (1 - r))), r = distance / R dans ]0,1[.
	Kernel.Reset();
	const int32 R = Lenia.KernelRadius;
	float Sum = 0.f;
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			const float Dist = FMath::Sqrt(static_cast<float>(DX * DX + DY * DY)) / R;
			if (Dist <= 0.f || Dist >= 1.f) { continue; }
			const float W = FMath::Exp(4.f - 1.f / (Dist * (1.f - Dist)));
			if (W < 1e-4f) { continue; }
			Kernel.Add({ DX, DY, W });
			Sum += W;
		}
	}
	for (FKernelTap& Tap : Kernel)
	{
		Tap.W /= Sum; // normalisation : le potentiel U reste dans [0,1]
	}
}

void AGaiaFloraManager::InitializeFromWorld(AGaiaWorldGenerator* InWorld, int32 Seed)
{
	ClearAll();
	if (!InWorld || !InWorld->IsGenerated())
	{
		return;
	}
	WorldGen = InWorld;
	Rng.Initialize(Seed);
	Res = InWorld->GetResolution();
	const int32 Num = Res * Res;

	Moss.Init(0.f, Num);
	MossNext.Init(0.f, Num);
	Fungus.Init(0, Num);
	FungusNext.Init(0, Num);
	CoralCells.Init(0, Num);
	CoralNext.Init(0, Num);
	Nutrients.Init(0.f, Num);
	MossSuitability.Init(0.f, Num);
	Humidity.Init(0.f, Num);
	IsReef.Init(0, Num);
	Biomass.Init(0.f, Num);
	Overlay.Init(FLinearColor::Transparent, Num);

	// Couplage Monde -> Flore : le biome fixe l'aptitude de la mousse, l'humidite module les regles.
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const int32 i = Idx(X, Y);
			const EGaiaBiome B = InWorld->GetBiomeAtGrid(X, Y);
			Humidity[i] = InWorld->GetMoistureAtGrid(X, Y);
			float Suit = 0.f;
			switch (B)
			{
			case EGaiaBiome::Grassland: Suit = 1.f; break;
			case EGaiaBiome::Forest:	Suit = 0.9f; break;
			case EGaiaBiome::Swamp:		Suit = 0.85f; break;
			case EGaiaBiome::Beach:		Suit = 0.25f; break;
			case EGaiaBiome::Mountain:	Suit = 0.2f; break;
			case EGaiaBiome::Desert:	Suit = -0.3f; break;
			default:					Suit = -1.f; break; // eau, neige
			}
			MossSuitability[i] = Suit > 0.f ? Suit * FMath::Lerp(0.6f, 1.2f, Humidity[i]) : Suit;
			IsReef[i] = (B == EGaiaBiome::Reef) ? 1 : 0;
		}
	}

	BuildKernel();

	// Ensemencement initial : taches de mousse, de mycelium (zones humides) et de corail.
	for (int32 n = 0; n < Res * Res / 90; ++n)
	{
		const int32 X = Rng.RandRange(0, Res - 1);
		const int32 Y = Rng.RandRange(0, Res - 1);
		if (MossSuitability[Idx(X, Y)] > 0.f)
		{
			SeedPatch(Moss, X, Y, Lenia.KernelRadius, 0.9f);
		}
	}
	for (int32 i = 0; i < Num; ++i)
	{
		if (MossSuitability[i] > 0.f && Humidity[i] >= Mycelium.MinHumidity && Rng.FRand() < 0.12f)
		{
			Fungus[i] = 1;
		}
		if (IsReef[i] && Rng.FRand() < 0.2f)
		{
			CoralCells[i] = 1;
		}
	}

	// Plantes L-system : placement initial selon les biomes preferes de chaque espece.
	for (int32 s = 0; s < Species.Num(); ++s)
	{
		for (int32 n = 0; n < Species[s].InitialCount && Plants.Num() < MaxPlants; ++n)
		{
			FVector Location;
			if (InWorld->FindRandomLocation(Rng, Species[s].PreferredBiomes, Location, 60))
			{
				Location += FVector(Rng.FRandRange(-150.f, 150.f), Rng.FRandRange(-150.f, 150.f), 0.f);
				Location.Z = InWorld->GetGroundZ(Location);
				SpawnPlant(s, Location, Rng.FRandRange(0.6f, 1.f));
			}
		}
	}

	UpdateBiomassAndOverlay();
	UE_LOG(LogTemp, Log, TEXT("[GAIA] Flore initialisee : grille %dx%d, noyau Lenia %d prises, %d plantes"), Res, Res, Kernel.Num(), Plants.Num());
}

void AGaiaFloraManager::ClearAll()
{
	for (AGaiaPlant* Plant : Plants)
	{
		if (IsValid(Plant))
		{
			Plant->Destroy();
		}
	}
	Plants.Reset();
	Res = 0;
	StepCount = 0;
	TotalBiomass = 0.f;
}

void AGaiaFloraManager::SeedPatch(TArray<float>& Grid, int32 CX, int32 CY, int32 Radius, float MaxValue)
{
	for (int32 DY = -Radius; DY <= Radius; ++DY)
	{
		for (int32 DX = -Radius; DX <= Radius; ++DX)
		{
			const int32 X = CX + DX, Y = CY + DY;
			if (InBounds(X, Y) && DX * DX + DY * DY <= Radius * Radius && MossSuitability[Idx(X, Y)] > 0.f)
			{
				Grid[Idx(X, Y)] = FMath::Max(Grid[Idx(X, Y)], Rng.FRand() * MaxValue);
			}
		}
	}
}

AGaiaPlant* AGaiaFloraManager::SpawnPlant(int32 SpeciesIndex, const FVector& Location, float InitialGrowth)
{
	if (!Species.IsValidIndex(SpeciesIndex) || !PlantClass)
	{
		return nullptr;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.Owner = this;
	AGaiaPlant* Plant = GetWorld()->SpawnActor<AGaiaPlant>(PlantClass, Location, FRotator::ZeroRotator, SpawnParams);
	if (Plant)
	{
		Plant->InitPlant(Species[SpeciesIndex], Rng.RandHelper(MAX_int32), PlantMaterial, InitialGrowth);
		Plants.Add(Plant);
	}
	return Plant;
}

// ------------------------------------------------------------------------------------------------
// Simulation
// ------------------------------------------------------------------------------------------------

void AGaiaFloraManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Res == 0)
	{
		return;
	}

	StepAccumulator += DeltaSeconds;
	if (StepAccumulator >= StepInterval)
	{
		StepAccumulator = 0.f;
		++StepCount;
		StepLenia();
		if (StepCount % FMath::Max(1, Mycelium.StepEvery) == 0) { StepMycelium(); }
		if (StepCount % FMath::Max(1, Coral.StepEvery) == 0) { StepCoral(); }
		UpdateBiomassAndOverlay();
		if (StepCount % 150 == 0)
		{
			UE_LOG(LogTemp, Log, TEXT("[GAIA] t=%.0fs  %s  |  biomasse totale %.0f"), GetWorld()->GetTimeSeconds(), *GetDescription(), TotalBiomass);
		}
	}

	DispersalAccumulator += DeltaSeconds;
	if (DispersalAccumulator >= SeedDispersalInterval)
	{
		DispersalAccumulator = 0.f;
		UpdatePlants();
	}
}

void AGaiaFloraManager::StepLenia()
{
	const FGaiaLeniaParams P = Lenia;
	const float TwoSigmaSq = 2.f * P.Sigma * P.Sigma;

	// Chaque ligne est independante : calcul parallele.
	ParallelFor(Res, [this, &P, TwoSigmaSq](int32 Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const int32 i = Idx(X, Y);
			const float A = Moss[i];
			const float Suit = MossSuitability[i];
			if (Suit <= 0.f)
			{
				// Milieu hostile : la mousse depérit.
				MossNext[i] = FMath::Max(0.f, A - P.Dt * 0.5f);
				continue;
			}

			// Potentiel U = convolution du noyau annulaire avec l'etat (bords = vide).
			float U = 0.f;
			for (const FKernelTap& Tap : Kernel)
			{
				const int32 NX = X + Tap.DX, NY = Y + Tap.DY;
				if (NX >= 0 && NY >= 0 && NX < Res && NY < Res)
				{
					U += Tap.W * Moss[NY * Res + NX];
				}
			}

			// Fonction de croissance gaussienne, centree sur Mu decale par l'humidite locale.
			const float MuLocal = P.Mu + (0.5f - Humidity[i]) * P.HumidityInfluence;
			float G = 2.f * FMath::Exp(-FMath::Square(U - MuLocal) / TwoSigmaSq) - 1.f;
			G += Nutrients[i] * P.NutrientBoost;

			float Next = A + P.Dt * (G > 0.f ? G * Suit : G);
			if (Fungus[i])
			{
				Next -= P.Dt * Mycelium.MossContamination; // contamination par le mycelium
			}
			MossNext[i] = FMath::Clamp(Next, 0.f, 1.f);
		}
	});
	Swap(Moss, MossNext);

	// Nutriments : lente disparition.
	for (float& N : Nutrients)
	{
		N *= 0.985f;
	}

	// Regeneration : spores portees par le vent (serie : utilise le generateur aleatoire).
	const int32 Draws = FMath::Max(1, FMath::RoundToInt(Res * Res * P.SporeChance));
	for (int32 n = 0; n < Draws; ++n)
	{
		const int32 X = Rng.RandRange(0, Res - 1);
		const int32 Y = Rng.RandRange(0, Res - 1);
		if (MossSuitability[Idx(X, Y)] > 0.f)
		{
			SeedPatch(Moss, X, Y, FMath::Max(2, Lenia.KernelRadius / 2), 0.8f);
		}
	}
}

void AGaiaFloraManager::StepMycelium()
{
	const FGaiaLifeParams P = Mycelium;
	int32 Alive = 0;
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const int32 i = Idx(X, Y);
			int32 N = 0;
			for (int32 DY = -1; DY <= 1; ++DY)
			{
				for (int32 DX = -1; DX <= 1; ++DX)
				{
					if ((DX || DY) && InBounds(X + DX, Y + DY)) { N += Fungus[Idx(X + DX, Y + DY)]; }
				}
			}
			const bool bHabitable = MossSuitability[i] > 0.f;
			uint8 Next = 0;
			if (Fungus[i])
			{
				Next = (bHabitable && N >= P.SurviveMin && N <= P.SurviveMax) ? 1 : 0;
				if (!Next)
				{
					Nutrients[i] = FMath::Min(1.f, Nutrients[i] + P.DecompositionNutrient); // decomposition
				}
			}
			else
			{
				Next = (bHabitable && Humidity[i] >= P.MinHumidity && N >= P.BirthMin && N <= P.BirthMax) ? 1 : 0;
			}
			FungusNext[i] = Next;
			Alive += Next;
		}
	}
	Swap(Fungus, FungusNext);

	// Re-ensemencement dans les zones humides si le mycelium s'eteint.
	if (Alive < Res * Res / 200)
	{
		for (int32 n = 0; n < 20; ++n)
		{
			const int32 X = Rng.RandRange(1, Res - 2);
			const int32 Y = Rng.RandRange(1, Res - 2);
			if (Humidity[Idx(X, Y)] >= P.MinHumidity && MossSuitability[Idx(X, Y)] > 0.f)
			{
				for (int32 k = 0; k < 5; ++k)
				{
					Fungus[Idx(X + Rng.RandRange(-1, 1), Y + Rng.RandRange(-1, 1))] = 1;
				}
			}
		}
	}
}

void AGaiaFloraManager::StepCoral()
{
	int32 Alive = 0;
	for (int32 Y = 0; Y < Res; ++Y)
	{
		for (int32 X = 0; X < Res; ++X)
		{
			const int32 i = Idx(X, Y);
			if (!IsReef[i])
			{
				CoralNext[i] = 0;
				continue;
			}
			int32 N = 0;
			for (int32 DY = -1; DY <= 1; ++DY)
			{
				for (int32 DX = -1; DX <= 1; ++DX)
				{
					if ((DX || DY) && InBounds(X + DX, Y + DY)) { N += CoralCells[Idx(X + DX, Y + DY)]; }
				}
			}
			if (CoralCells[i])
			{
				CoralNext[i] = Rng.FRand() < Coral.DeathRate ? 0 : 1;
			}
			else
			{
				CoralNext[i] = Rng.FRand() < Coral.SpreadRate * (N / 8.f) ? 1 : 0;
			}
			Alive += CoralNext[i];
		}
	}
	Swap(CoralCells, CoralNext);

	if (Alive == 0)
	{
		for (int32 i = 0; i < CoralCells.Num(); ++i)
		{
			if (IsReef[i] && Rng.FRand() < 0.05f) { CoralCells[i] = 1; }
		}
	}
}

void AGaiaFloraManager::UpdateBiomassAndOverlay()
{
	// Biomasse = somme ponderee des trois automates : c'est la "carte de ressources" de la partie 3.
	static const FLinearColor MossColor(0.16f, 0.42f, 0.10f);   // vert profond : la mousse "enrichit" le sol
	static const FLinearColor FungusColor(0.36f, 0.26f, 0.38f);
	static const FLinearColor CoralColor(0.95f, 0.52f, 0.46f);

	TotalBiomass = 0.f;
	for (int32 i = 0; i < Biomass.Num(); ++i)
	{
		Biomass[i] = Moss[i] + Fungus[i] * 0.6f + CoralCells[i] * 0.8f;
		TotalBiomass += Biomass[i];

		FLinearColor C = MossColor;
		C.A = Moss[i] * 0.32f; // discret : on lit la biomasse sans masquer les biomes
		if (Fungus[i]) { C = FungusColor; C.A = 0.22f; }
		if (CoralCells[i]) { C = CoralColor; C.A = 0.45f; }
		Overlay[i] = C;
	}

	if (bPaintTerrain && WorldGen.IsValid())
	{
		WorldGen->ApplyColorOverlay(Overlay);
	}
}

void AGaiaFloraManager::UpdatePlants()
{
	AGaiaWorldGenerator* World = WorldGen.Get();
	if (!World)
	{
		return;
	}

	Plants.RemoveAll([](const TObjectPtr<AGaiaPlant>& P) { return !IsValid(P); });

	// Croissance des plantes modulee par la biomasse locale de l'automate.
	for (AGaiaPlant* Plant : Plants)
	{
		Plant->SetGrowthMultiplier(0.4f + 1.5f * GetBiomassAt(Plant->GetActorLocation()));
	}

	// Dispersion des graines : une plante adulte peut faire germer un rejeton a proximite.
	if (Plants.Num() >= MaxPlants || Plants.Num() == 0)
	{
		return;
	}
	for (int32 Attempt = 0; Attempt < 3; ++Attempt)
	{
		AGaiaPlant* Parent = Plants[Rng.RandRange(0, Plants.Num() - 1)];
		if (Parent->GetGrowth() < 0.8f)
		{
			continue;
		}
		const FVector Offset = FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * Rng.FRandRange(300.f, 1200.f);
		FVector Location = Parent->GetActorLocation() + Offset;
		if (!World->IsInsideWorld(Location, 400.f))
		{
			continue;
		}
		const int32 SpeciesIndex = Species.IndexOfByPredicate([Parent](const FGaiaPlantSpecies& S) { return S.Name == Parent->GetSpecies().Name; });
		if (SpeciesIndex == INDEX_NONE || !Species[SpeciesIndex].PreferredBiomes.Contains(World->GetBiomeAt(Location)))
		{
			continue;
		}
		// Germination seulement si le sol est vivant (ou s'il s'agit d'un recif).
		if (GetBiomassAt(Location) < 0.15f && !GaiaBiome::IsWater(World->GetBiomeAt(Location)))
		{
			continue;
		}
		Location.Z = World->GetGroundZ(Location);
		SpawnPlant(SpeciesIndex, Location, 0.1f);
		break;
	}
}

// ------------------------------------------------------------------------------------------------
// Interface faune
// ------------------------------------------------------------------------------------------------

float AGaiaFloraManager::GetBiomassAt(const FVector& Location) const
{
	if (Res == 0 || !WorldGen.IsValid()) { return 0.f; }
	const FIntPoint G = WorldGen->WorldToGrid(Location);
	return Biomass[Idx(G.X, G.Y)];
}

FVector AGaiaFloraManager::GetBiomassGradient(const FVector& Location, int32 SampleRadiusCells) const
{
	if (Res == 0 || !WorldGen.IsValid()) { return FVector::ZeroVector; }
	const FIntPoint G = WorldGen->WorldToGrid(Location);
	FVector Dir = FVector::ZeroVector;
	const float Here = Biomass[Idx(G.X, G.Y)];
	for (int32 DY = -SampleRadiusCells; DY <= SampleRadiusCells; DY += FMath::Max(1, SampleRadiusCells / 2))
	{
		for (int32 DX = -SampleRadiusCells; DX <= SampleRadiusCells; DX += FMath::Max(1, SampleRadiusCells / 2))
		{
			if ((!DX && !DY) || !InBounds(G.X + DX, G.Y + DY)) { continue; }
			const float Delta = Biomass[Idx(G.X + DX, G.Y + DY)] - Here;
			Dir += FVector(DX, DY, 0.f).GetSafeNormal() * Delta;
		}
	}
	// Grille alignee sur les axes de l'acteur monde.
	return WorldGen->GetActorTransform().TransformVectorNoScale(Dir).GetSafeNormal2D();
}

float AGaiaFloraManager::ConsumeBiomass(const FVector& Location, float Amount)
{
	if (Res == 0 || !WorldGen.IsValid()) { return 0.f; }
	const FIntPoint G = WorldGen->WorldToGrid(Location);
	float Taken = 0.f;
	for (int32 DY = -1; DY <= 1 && Taken < Amount; ++DY)
	{
		for (int32 DX = -1; DX <= 1 && Taken < Amount; ++DX)
		{
			if (!InBounds(G.X + DX, G.Y + DY)) { continue; }
			const int32 i = Idx(G.X + DX, G.Y + DY);
			const float FromMoss = FMath::Min(Moss[i], Amount - Taken);
			Moss[i] -= FromMoss;
			Taken += FromMoss;
			if (Taken < Amount && Fungus[i])
			{
				Fungus[i] = 0;
				Taken += 0.6f;
			}
			if (Taken < Amount && CoralCells[i])
			{
				CoralCells[i] = 0;
				Taken += 0.8f;
			}
		}
	}
	return FMath::Min(Taken, Amount);
}

void AGaiaFloraManager::Fertilize(const FVector& Location, float Amount)
{
	if (Res == 0 || !WorldGen.IsValid()) { return; }
	const FIntPoint G = WorldGen->WorldToGrid(Location);
	for (int32 DY = -2; DY <= 2; ++DY)
	{
		for (int32 DX = -2; DX <= 2; ++DX)
		{
			if (InBounds(G.X + DX, G.Y + DY))
			{
				float& N = Nutrients[Idx(G.X + DX, G.Y + DY)];
				N = FMath::Min(1.f, N + Amount);
			}
		}
	}
}

int32 AGaiaFloraManager::GetPlantCount() const
{
	return Plants.Num();
}

FString AGaiaFloraManager::GetDescription() const
{
	int32 FungusCount = 0, CoralCount = 0;
	float MossSum = 0.f;
	for (int32 i = 0; i < Moss.Num(); ++i)
	{
		MossSum += Moss[i];
		FungusCount += Fungus[i];
		CoralCount += CoralCells[i];
	}
	return FString::Printf(TEXT("Plantes L-system : %d  |  Mousse (Lenia) : %.0f  |  Mycelium (Life) : %d  |  Corail : %d"),
		Plants.Num(), MossSum, FungusCount, CoralCount);
}

void AGaiaFloraManager::ExportSpeciesMeshes() const
{
	const FString Dir = GaiaExport::GetExportRoot() / TEXT("Flora") / TEXT("Meshes");
	IFileManager::Get().MakeDirectory(*Dir, true);
	for (int32 SpeciesIndex = 0; SpeciesIndex < Species.Num(); ++SpeciesIndex)
	{
		const FGaiaPlantSpecies& Sp = Species[SpeciesIndex];
		FRandomStream ShapeRng(1234 + SpeciesIndex);
		FGaiaMeshData Data;
		FGaiaLSystem::BuildMesh(FGaiaLSystem::Expand(Sp, ShapeRng), Sp, ShapeRng, Data);

		// L'importeur OBJ d'Unreal inverse seulement Y (repere direct -> indirect) : on ecrit (X, -Y, Z) et on inverse
		// l'ordre des sommets de chaque triangle pour garder les faces visibles vers l'exterieur.
		FString Obj = FString::Printf(TEXT("# Projet GAIA - L-system '%s' (%d sommets)\n"), *Sp.Name.ToString(), Data.Vertices.Num());
		for (int32 i = 0; i < Data.Vertices.Num(); ++i)
		{
			const FVector& V = Data.Vertices[i];
			const FLinearColor C = Data.Colors.IsValidIndex(i) ? Data.Colors[i] : FLinearColor::White;
			Obj += FString::Printf(TEXT("v %.3f %.3f %.3f %.4f %.4f %.4f\n"), V.X, -V.Y, V.Z, C.R, C.G, C.B);
		}
		for (const FVector& N : Data.Normals)
		{
			Obj += FString::Printf(TEXT("vn %.4f %.4f %.4f\n"), N.X, -N.Y, N.Z);
		}
		for (int32 t = 0; t + 2 < Data.Triangles.Num(); t += 3)
		{
			const int32 A = Data.Triangles[t] + 1, B = Data.Triangles[t + 1] + 1, C = Data.Triangles[t + 2] + 1;
			Obj += FString::Printf(TEXT("f %d//%d %d//%d %d//%d\n"), A, A, C, C, B, B);
		}
		FString SafeName = Sp.Name.ToString().Replace(TEXT("-"), TEXT("")).Replace(TEXT(" "), TEXT(""));
		const FString Path = Dir / FString::Printf(TEXT("SM_Gaia_Plant_%s.obj"), *SafeName);
		FFileHelper::SaveStringToFile(Obj, *Path);
		UE_LOG(LogTemp, Log, TEXT("[GAIA] Export OK : %s"), *Path);
	}
}

void AGaiaFloraManager::ExportBiomassMap() const
{
	if (Res == 0) { return; }
	const FString Dir = GaiaExport::GetExportRoot() / TEXT("Flora");
	IFileManager::Get().MakeDirectory(*Dir, true);

	TArray<uint8> Gray;
	TArray<FColor> LayerPixels;
	Gray.SetNumUninitialized(Res * Res);
	LayerPixels.SetNumUninitialized(Res * Res);
	for (int32 i = 0; i < Res * Res; ++i)
	{
		Gray[i] = static_cast<uint8>(FMath::Clamp(Biomass[i] / 1.5f, 0.f, 1.f) * 255.f);
		// R = mycelium, G = mousse Lenia, B = corail
		LayerPixels[i] = FColor(Fungus[i] * 255, static_cast<uint8>(Moss[i] * 255.f), CoralCells[i] * 255, 255);
	}
	GaiaExport::SaveGray8(Dir / TEXT("biomass.png"), Res, Res, Gray);
	GaiaExport::SaveColor(Dir / TEXT("automata_layers_rgb.png"), Res, Res, LayerPixels);
	GaiaExport::SaveCSV(Dir / TEXT("biomass.csv"), Res, Res, [this](int32 X, int32 Y)
	{
		return FString::SanitizeFloat(Biomass[Y * Res + X], 3);
	});
}
