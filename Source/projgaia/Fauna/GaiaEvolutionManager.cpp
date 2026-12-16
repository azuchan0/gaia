// Projet GAIA - Partie 3 : implementation de l'algorithme genetique et des populations.
#include "Fauna/GaiaEvolutionManager.h"

#include "Components/CapsuleComponent.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Core/GaiaExport.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "World/GaiaWorldGenerator.h"

AGaiaEvolutionManager::AGaiaEvolutionManager()
{
	PrimaryActorTick.bCanEverTick = true;

	// Herbivore gregaire : forme des troupeaux (boids), broute la mousse et les plantes.
	{
		FGaiaSpeciesConfig& S = Species.AddDefaulted_GetRef();
		S.SpeciesId = TEXT("Paturon");
		S.DisplayName = FText::FromString(TEXT("Paturon (herbivore)"));
		S.Diet = EGaiaDiet::Herbivore;
		S.CreatureClass = AGaiaCreature::StaticClass();
		S.Color = FLinearColor(0.8f, 0.7f, 0.45f);
		S.BaseHealth = 80.f; S.BaseDamage = 6.f; S.BaseSpeed = 400.f;
		S.InitialCount = 28; S.MinPopulation = 12; S.MaxPopulation = 55;
		S.SpawnBiomes = { EGaiaBiome::Grassland, EGaiaBiome::Forest, EGaiaBiome::Swamp };
	}
	// Predateur en meute legere.
	{
		FGaiaSpeciesConfig& S = Species.AddDefaulted_GetRef();
		S.SpeciesId = TEXT("Croc");
		S.DisplayName = FText::FromString(TEXT("Croc (carnivore)"));
		S.Diet = EGaiaDiet::Carnivore;
		S.CreatureClass = AGaiaCreature::StaticClass();
		S.Color = FLinearColor(0.3f, 0.25f, 0.32f);
		S.BaseHealth = 110.f; S.BaseDamage = 15.f; S.BaseSpeed = 470.f;
		S.InitialCount = 7; S.MinPopulation = 4; S.MaxPopulation = 14;
		S.SpawnBiomes = { EGaiaBiome::Forest, EGaiaBiome::Grassland, EGaiaBiome::Desert };
		S.StartLevelMin = 1; S.StartLevelMax = 3;
	}
	// Colosse omnivore : rare, lent, tres dangereux. Le joueur debutant doit le fuir.
	{
		FGaiaSpeciesConfig& S = Species.AddDefaulted_GetRef();
		S.SpeciesId = TEXT("Colosse");
		S.DisplayName = FText::FromString(TEXT("Colosse (omnivore)"));
		S.Diet = EGaiaDiet::Omnivore;
		S.CreatureClass = AGaiaCreature::StaticClass();
		S.Color = FLinearColor(0.45f, 0.2f, 0.12f);
		S.BaseHealth = 260.f; S.BaseDamage = 26.f; S.BaseSpeed = 320.f;
		S.InitialCount = 3; S.MinPopulation = 2; S.MaxPopulation = 4;
		S.SpawnBiomes = { EGaiaBiome::Mountain, EGaiaBiome::Forest, EGaiaBiome::Desert };
		S.StartLevelMin = 3; S.StartLevelMax = 5;
	}
}

void AGaiaEvolutionManager::BeginPlay()
{
	Super::BeginPlay();
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->SetEvolutionManager(this);
	}
}

void AGaiaEvolutionManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bInitialized)
	{
		ExportFitnessCurve();
	}
	Super::EndPlay(EndPlayReason);
}

FString AGaiaEvolutionManager::GetLogPath() const
{
	return GaiaExport::GetExportRoot() / TEXT("Evolution") / TEXT("evolution_log.csv");
}

void AGaiaEvolutionManager::AppendLogLine(const FString& Line) const
{
	FFileHelper::SaveStringToFile(Line + TEXT("\n"), *GetLogPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(), FILEWRITE_Append);
}

// ------------------------------------------------------------------------------------------------
// Population
// ------------------------------------------------------------------------------------------------

void AGaiaEvolutionManager::InitializePopulation(int32 Seed)
{
	ClearPopulation();
	Rng.Initialize(Seed);
	Runtime.Reset();

	IFileManager::Get().MakeDirectory(*(GaiaExport::GetExportRoot() / TEXT("Evolution")), true);
	FFileHelper::SaveStringToFile(TEXT("time,species,generation,fitness,lifetime,food,kills,offspring,level,size,speed,aggression,sociability\n"),
		*GetLogPath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	if (!Gen || !Gen->IsGenerated())
	{
		UE_LOG(LogTemp, Warning, TEXT("[GAIA] Pas de monde genere : population non initialisee."));
		return;
	}

	for (const FGaiaSpeciesConfig& Config : Species)
	{
		Runtime.Add(Config.SpeciesId);
		for (int32 i = 0; i < Config.InitialCount; ++i)
		{
			FVector Location;
			if (Gen->FindRandomLocation(Rng, Config.SpawnBiomes, Location) || Gen->FindRandomLocation(Rng, {}, Location))
			{
				SpawnCreature(Config, GaiaGenetics::MakeRandom(Rng), Location, Rng.RandRange(Config.StartLevelMin, Config.StartLevelMax));
			}
		}
	}
	bInitialized = true;
	UE_LOG(LogTemp, Log, TEXT("[GAIA] Population initiale : %d creatures"), Population.Num());
}

void AGaiaEvolutionManager::ClearPopulation()
{
	for (AGaiaCreature* C : Population)
	{
		if (IsValid(C))
		{
			C->OnCreatureDied.RemoveAll(this);
			if (AController* Ctrl = C->GetController())
			{
				Ctrl->Destroy();
			}
			C->Destroy();
		}
	}
	Population.Reset();
	bInitialized = false;
}

AGaiaCreature* AGaiaEvolutionManager::SpawnCreature(const FGaiaSpeciesConfig& Config, const FGaiaGenome& Genome, const FVector& GroundLocation, int32 Level)
{
	UClass* Class = Config.CreatureClass ? *Config.CreatureClass : AGaiaCreature::StaticClass();
	const FVector Location = GroundLocation + FVector(0.f, 0.f, 90.f * Genome.Size + 30.f);
	const FTransform Transform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Location);

	AGaiaCreature* Creature = GetWorld()->SpawnActorDeferred<AGaiaCreature>(Class, Transform, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Creature)
	{
		return nullptr;
	}
	Creature->BaseMaxHealth = Config.BaseHealth;
	Creature->BaseDamage = Config.BaseDamage;
	Creature->BaseSpeed = Config.BaseSpeed;
	Creature->DisplayName = Config.DisplayName;
	Creature->InitializeCreature(Config.SpeciesId, Config.Diet, Genome, Config.Color, Level);
	Creature->FinishSpawning(Transform);

	// Les creatures de depart a haut niveau portent deja des mutations (lisibilite du danger).
	for (int32 L = 2; L <= Level; ++L)
	{
		const TArray<FGaiaMutation> Choices = Creature->RollMutationChoices(1);
		if (Choices.Num() > 0)
		{
			Creature->ApplyMutation(Choices[0]);
		}
	}

	Creature->OnCreatureDied.AddDynamic(this, &AGaiaEvolutionManager::HandleCreatureDied);
	Population.Add(Creature);
	return Creature;
}

void AGaiaEvolutionManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bInitialized)
	{
		return;
	}
	ManagementAccumulator += DeltaSeconds;
	if (ManagementAccumulator >= ManagementInterval)
	{
		ManagementAccumulator = 0.f;
		ManagePopulations();
	}
}

void AGaiaEvolutionManager::ManagePopulations()
{
	Population.RemoveAll([](const TObjectPtr<AGaiaCreature>& C) { return !IsValid(C) || C->IsDead(); });

	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	if (!Gen)
	{
		return;
	}

	if (FMath::Fmod(GetWorld()->GetTimeSeconds(), 30.f) < ManagementInterval)
	{
		FString Line;
		for (const FGaiaSpeciesConfig& Config : Species)
		{
			const FGaiaSpeciesRuntime* State = Runtime.Find(Config.SpeciesId);
			Line += FString::Printf(TEXT("%s=%d (gen %d)  "), *Config.SpeciesId.ToString(),
				Population.FilterByPredicate([&Config](const TObjectPtr<AGaiaCreature>& C) { return C->SpeciesId == Config.SpeciesId; }).Num(),
				State ? State->HighestGeneration : 0);
		}
		UE_LOG(LogTemp, Log, TEXT("[GAIA] t=%.0fs  Populations : %s | %.0f FPS"), GetWorld()->GetTimeSeconds(), *Line, 1.f / FMath::Max(GetWorld()->GetDeltaSeconds(), 0.0001f));
	}

	for (const FGaiaSpeciesConfig& Config : Species)
	{
		TArray<AGaiaCreature*> Members;
		for (AGaiaCreature* C : Population)
		{
			if (C->SpeciesId == Config.SpeciesId) { Members.Add(C); }
		}

		// Reproduction naturelle.
		int32 AliveCount = Members.Num();
		for (AGaiaCreature* C : Members)
		{
			if (TryReproduce(C, Config, AliveCount))
			{
				++AliveCount; // la capacite de charge tient compte des naissances de cette passe
			}
		}

		// Reintroduction depuis l'archive si l'espece s'effondre.
		FGaiaSpeciesRuntime& State = Runtime.FindOrAdd(Config.SpeciesId);
		int32 Alive = AliveCount;
		while (Alive < Config.MinPopulation)
		{
			FVector Location;
			if (!Gen->FindRandomLocation(Rng, Config.SpawnBiomes, Location) && !Gen->FindRandomLocation(Rng, {}, Location))
			{
				break;
			}
			const FGaiaGenome Child = BreedFromArchive(State);
			if (SpawnCreature(Config, Child, Location, Config.StartLevelMin))
			{
				GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>()->PushEvent(FString::Printf(
					TEXT("Reintroduction : %s G%d (issu des meilleurs genomes)"), *Config.SpeciesId.ToString(), Child.Generation), Config.SpeciesId, 1);
			}
			State.HighestGeneration = FMath::Max(State.HighestGeneration, Child.Generation);
			++State.Births;
			++Alive;
		}
	}
}

bool AGaiaEvolutionManager::TryReproduce(AGaiaCreature* Parent, const FGaiaSpeciesConfig& Config, int32 Alive)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Alive >= Config.MaxPopulation
		|| Parent->GetEnergyRatio() < GA.ReproductionEnergyRatio
		|| Parent->TimeAlive < GA.MinAgeForReproduction
		|| Now - Parent->LastReproductionTime < GA.ReproductionCooldown)
	{
		return false;
	}

	// Partenaire : congenere proche et pas affame (reproduction sexuee = croisement).
	AGaiaCreature* Mate = nullptr;
	float BestDist = GA.MateSearchRadius;
	for (AGaiaCreature* Other : Population)
	{
		if (Other == Parent || Other->SpeciesId != Parent->SpeciesId || Other->GetEnergyRatio() < 0.4f)
		{
			continue;
		}
		const float Dist = FVector::Dist2D(Parent->GetActorLocation(), Other->GetActorLocation());
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Mate = Other;
		}
	}

	FGaiaGenome Child = Mate ? GaiaGenetics::Crossover(Parent->Genome, Mate->Genome, Rng) : Parent->Genome;
	GaiaGenetics::Mutate(Child, GA.MutationRate, GA.MutationStrength, Rng);
	Child.Generation = FMath::Max(Parent->Genome.Generation, Mate ? Mate->Genome.Generation : 0) + 1;

	const FVector Offset = FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * 250.f;
	FVector Location = Parent->GetActorLocation() + Offset;
	if (const AGaiaWorldGenerator* Gen = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>()->GetWorldGenerator())
	{
		if (Gen->IsWaterAt(Location)) { Location = Parent->GetActorLocation(); }
		Location.Z = Gen->GetGroundZ(Location);
	}

	if (SpawnCreature(Config, Child, Location, 1))
	{
		Parent->Energy -= Parent->MaxEnergy * GA.ReproductionCost;
		Parent->Offspring++;
		Parent->LastReproductionTime = Now;
		if (Mate)
		{
			Mate->Offspring++;
		}
		FGaiaSpeciesRuntime& State = Runtime.FindOrAdd(Config.SpeciesId);
		UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
		if (Eco && Child.Generation > State.HighestGeneration)
		{
			Eco->PushEvent(FString::Printf(TEXT("Nouvelle generation : %s G%d"), *Config.SpeciesId.ToString(), Child.Generation), Config.SpeciesId, 2);
		}
		else if (Eco)
		{
			Eco->PushEventThrottled(FString::Printf(TEXT("Naissance : %s G%d%s"), *Config.SpeciesId.ToString(), Child.Generation,
				Mate ? TEXT("") : TEXT(" (clone)")), Config.SpeciesId, 0, FName(*(Config.SpeciesId.ToString() + TEXT(".birth"))), 10.f);
		}
		State.HighestGeneration = FMath::Max(State.HighestGeneration, Child.Generation);
		++State.Births;
		return true;
	}
	return false;
}

FGaiaGenome AGaiaEvolutionManager::BreedFromArchive(const FGaiaSpeciesRuntime& State)
{
	if (State.Archive.Num() < 2)
	{
		return GaiaGenetics::MakeRandom(Rng);
	}
	// Selection par tournoi de deux parents, croisement, mutation.
	const FGaiaScoredGenome* A = GaiaGenetics::TournamentSelect(State.Archive, GA.TournamentSize, Rng);
	const FGaiaScoredGenome* B = GaiaGenetics::TournamentSelect(State.Archive, GA.TournamentSize, Rng);
	FGaiaGenome Child = GaiaGenetics::Crossover(A->Genome, B->Genome, Rng);
	GaiaGenetics::Mutate(Child, GA.MutationRate, GA.MutationStrength, Rng);
	Child.Generation = FMath::Max(A->Genome.Generation, B->Genome.Generation) + 1;
	return Child;
}

// ------------------------------------------------------------------------------------------------
// Selection naturelle : enregistrement a la mort
// ------------------------------------------------------------------------------------------------

void AGaiaEvolutionManager::HandleCreatureDied(AGaiaCreature* Creature, AActor* Killer)
{
	if (!Creature)
	{
		return;
	}
	FGaiaSpeciesRuntime& State = Runtime.FindOrAdd(Creature->SpeciesId);
	const float Fitness = Creature->GetFitness();
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		if (const AGaiaCreature* Hunter = Cast<AGaiaCreature>(Killer))
		{
			Eco->PushEvent(FString::Printf(TEXT("%s Nv%d devore un %s G%d"), *Hunter->SpeciesId.ToString(), Hunter->Level,
				*Creature->SpeciesId.ToString(), Creature->Genome.Generation), Hunter->SpeciesId, 1);
		}
		else
		{
			Eco->PushEventThrottled(FString::Printf(TEXT("Un %s G%d meurt %s"), *Creature->SpeciesId.ToString(), Creature->Genome.Generation,
				Creature->Energy <= 0.f ? TEXT("de faim") : TEXT("d'epuisement")), Creature->SpeciesId, 0, FName(*(Creature->SpeciesId.ToString() + TEXT(".death"))), 10.f);
		}
	}
	const FGaiaGenome& G = Creature->Genome;
	++State.Deaths;

	// Statistiques de la generation de l'individu.
	if (State.History.Num() <= G.Generation)
	{
		const int32 OldNum = State.History.Num();
		State.History.SetNum(G.Generation + 1);
		for (int32 i = OldNum; i < State.History.Num(); ++i) { State.History[i].Generation = i; }
	}
	FGaiaGenerationStats& Stats = State.History[G.Generation];
	Stats.Count++;
	Stats.SumFitness += Fitness;
	Stats.MaxFitness = FMath::Max(Stats.MaxFitness, Fitness);
	Stats.SumLifetime += Creature->TimeAlive;
	Stats.SumSize += G.Size;
	Stats.SumSpeed += G.Speed;
	Stats.SumAggression += G.Aggression;
	Stats.SumSociability += G.Sociability;

	// Archive des meilleurs genomes (elitisme).
	FGaiaScoredGenome& Entry = State.Archive.AddDefaulted_GetRef();
	Entry.Genome = G;
	Entry.Fitness = Fitness;
	State.Archive.Sort([](const FGaiaScoredGenome& A, const FGaiaScoredGenome& B) { return A.Fitness > B.Fitness; });
	if (State.Archive.Num() > GA.ArchiveSize)
	{
		State.Archive.SetNum(GA.ArchiveSize);
	}

	AppendLogLine(FString::Printf(TEXT("%.1f,%s,%d,%.2f,%.1f,%.1f,%d,%d,%d,%.3f,%.3f,%.3f,%.3f"),
		GetWorld()->GetTimeSeconds(), *Creature->SpeciesId.ToString(), G.Generation, Fitness, Creature->TimeAlive,
		Creature->FoodEaten, Creature->Kills, Creature->Offspring, Creature->Level, G.Size, G.Speed, G.Aggression, G.Sociability));
}

void AGaiaEvolutionManager::ExportFitnessCurve() const
{
	FString Csv = TEXT("species,generation,deaths,avg_fitness,max_fitness,avg_lifetime,avg_size,avg_speed,avg_aggression,avg_sociability\n");
	for (const TPair<FName, FGaiaSpeciesRuntime>& Pair : Runtime)
	{
		for (const FGaiaGenerationStats& S : Pair.Value.History)
		{
			if (S.Count == 0) { continue; }
			Csv += FString::Printf(TEXT("%s,%d,%d,%.2f,%.2f,%.1f,%.3f,%.3f,%.3f,%.3f\n"), *Pair.Key.ToString(), S.Generation, S.Count,
				S.AvgFitness(), S.MaxFitness, S.Avg(S.SumLifetime), S.Avg(S.SumSize), S.Avg(S.SumSpeed), S.Avg(S.SumAggression), S.Avg(S.SumSociability));
		}
	}
	const FString Path = GaiaExport::GetExportRoot() / TEXT("Evolution") / TEXT("fitness_curve.csv");
	FFileHelper::SaveStringToFile(Csv, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogTemp, Log, TEXT("[GAIA] Courbe de fitness exportee : %s"), *Path);
}
