#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/GaiaTypes.h"
#include "GaiaEcosystemSubsystem.generated.h"

class AGaiaWorldGenerator;
class AGaiaFloraManager;
class AGaiaEvolutionManager;
class AGaiaCreature;
class AGaiaPlant;

struct FGaiaEcoEvent
{
	float Time = 0.f;
	FString Text;
	FName Species;
	int32 Importance = 0;
};

UCLASS()
class PROJGAIA_API UGaiaEcosystemSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void SetWorldGenerator(AGaiaWorldGenerator* InGenerator);
	void SetFloraManager(AGaiaFloraManager* InFlora);
	void SetEvolutionManager(AGaiaEvolutionManager* InEvolution);

	UFUNCTION(BlueprintPure, Category = "Gaia")
	AGaiaWorldGenerator* GetWorldGenerator() const;

	UFUNCTION(BlueprintPure, Category = "Gaia")
	AGaiaFloraManager* GetFloraManager() const;

	UFUNCTION(BlueprintPure, Category = "Gaia")
	AGaiaEvolutionManager* GetEvolutionManager() const;

	void RegisterCreature(AGaiaCreature* Creature);
	void UnregisterCreature(AGaiaCreature* Creature);
	void RegisterPlant(AGaiaPlant* Plant);
	void UnregisterPlant(AGaiaPlant* Plant);

	const TArray<TWeakObjectPtr<AGaiaCreature>>& GetCreatures() const { return Creatures; }
	const TArray<TWeakObjectPtr<AGaiaPlant>>& GetPlants() const { return Plants; }

	UFUNCTION(BlueprintCallable, Category = "Gaia")
	AGaiaPlant* FindNearestEdiblePlant(const FVector& Location, float Radius) const;

	UFUNCTION(BlueprintPure, Category = "Gaia")
	int32 CountAliveCreatures(FName SpeciesId) const;

	void PushEvent(const FString& Text, FName Species = NAME_None, int32 Importance = 0);

	void PushEventThrottled(const FString& Text, FName Species, int32 Importance, FName ThrottleKey, float MinInterval);
	const TArray<FGaiaEcoEvent>& GetEvents() const { return Events; }

	TArray<FGaiaMutation> GetMutationPool() const;

private:
	TWeakObjectPtr<AGaiaWorldGenerator> WorldGenerator;
	TWeakObjectPtr<AGaiaFloraManager> FloraManager;
	TWeakObjectPtr<AGaiaEvolutionManager> EvolutionManager;

	TArray<TWeakObjectPtr<AGaiaCreature>> Creatures;
	TArray<TWeakObjectPtr<AGaiaPlant>> Plants;
	TArray<FGaiaEcoEvent> Events;
	TMap<FName, float> LastEventTimeByKey;
};
