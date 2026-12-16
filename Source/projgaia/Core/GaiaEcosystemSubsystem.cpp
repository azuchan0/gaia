// Projet GAIA - Implementation du sous-systeme d'ecosysteme.
#include "Core/GaiaEcosystemSubsystem.h"

#include "Core/GaiaDefaults.h"
#include "Fauna/GaiaEvolutionManager.h"
#include "Flora/GaiaFloraManager.h"
#include "EngineUtils.h"
#include "Fauna/GaiaCreature.h"
#include "Flora/GaiaPlant.h"
#include "Gameplay/GaiaGameMode.h"
#include "World/GaiaWorldGenerator.h"

void UGaiaEcosystemSubsystem::SetWorldGenerator(AGaiaWorldGenerator* InGenerator) { WorldGenerator = InGenerator; }
void UGaiaEcosystemSubsystem::SetFloraManager(AGaiaFloraManager* InFlora) { FloraManager = InFlora; }
void UGaiaEcosystemSubsystem::SetEvolutionManager(AGaiaEvolutionManager* InEvolution) { EvolutionManager = InEvolution; }
AGaiaFloraManager* UGaiaEcosystemSubsystem::GetFloraManager() const { return FloraManager.Get(); }
AGaiaEvolutionManager* UGaiaEcosystemSubsystem::GetEvolutionManager() const { return EvolutionManager.Get(); }

AGaiaWorldGenerator* UGaiaEcosystemSubsystem::GetWorldGenerator() const
{
	if (!WorldGenerator.IsValid())
	{
		// Repli : un generateur pose dans le niveau mais pas encore enregistre.
		for (TActorIterator<AGaiaWorldGenerator> It(GetWorld()); It; ++It)
		{
			const_cast<UGaiaEcosystemSubsystem*>(this)->WorldGenerator = *It;
			break;
		}
	}
	return WorldGenerator.Get();
}

void UGaiaEcosystemSubsystem::RegisterCreature(AGaiaCreature* Creature)
{
	Creatures.AddUnique(Creature);
}

void UGaiaEcosystemSubsystem::UnregisterCreature(AGaiaCreature* Creature)
{
	Creatures.RemoveAllSwap([Creature](const TWeakObjectPtr<AGaiaCreature>& Ptr) { return !Ptr.IsValid() || Ptr.Get() == Creature; });
}

void UGaiaEcosystemSubsystem::RegisterPlant(AGaiaPlant* Plant)
{
	Plants.AddUnique(Plant);
}

void UGaiaEcosystemSubsystem::UnregisterPlant(AGaiaPlant* Plant)
{
	Plants.RemoveAllSwap([Plant](const TWeakObjectPtr<AGaiaPlant>& Ptr) { return !Ptr.IsValid() || Ptr.Get() == Plant; });
}

AGaiaPlant* UGaiaEcosystemSubsystem::FindNearestEdiblePlant(const FVector& Location, float Radius) const
{
	AGaiaPlant* Best = nullptr;
	float BestDistSq = Radius * Radius;
	for (const TWeakObjectPtr<AGaiaPlant>& Ptr : Plants)
	{
		AGaiaPlant* Plant = Ptr.Get();
		if (!Plant || !IGaiaEdible::Execute_IsEdible(Plant))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(Location, Plant->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Plant;
		}
	}
	return Best;
}

int32 UGaiaEcosystemSubsystem::CountAliveCreatures(FName SpeciesId) const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Creatures)
	{
		if (Ptr.IsValid() && !Ptr->IsDead() && Ptr->SpeciesId == SpeciesId)
		{
			++Count;
		}
	}
	return Count;
}

TArray<FGaiaMutation> UGaiaEcosystemSubsystem::GetMutationPool() const
{
	if (const AGaiaGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGaiaGameMode>() : nullptr)
	{
		if (GM->MutationPool.Num() > 0)
		{
			return GM->MutationPool;
		}
	}
	return UGaiaDefaults::MakeDefaultMutations();
}

void UGaiaEcosystemSubsystem::PushEvent(const FString& Text, FName Species, int32 Importance)
{
	FGaiaEcoEvent& E = Events.AddDefaulted_GetRef();
	E.Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	E.Text = Text;
	E.Species = Species;
	E.Importance = Importance;
	if (Events.Num() > 60)
	{
		Events.RemoveAt(0, Events.Num() - 60);
	}
}

void UGaiaEcosystemSubsystem::PushEventThrottled(const FString& Text, FName Species, int32 Importance, FName ThrottleKey, float MinInterval)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	float& Last = LastEventTimeByKey.FindOrAdd(ThrottleKey, -1000.f);
	if (Now - Last < MinInterval)
	{
		return;
	}
	Last = Now;
	PushEvent(Text, Species, Importance);
}
