// Projet GAIA - Sous-systeme de monde : registre central reliant Monde, Flore et Faune.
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

/**
 * Point de rendez-vous des trois systemes. Chaque acteur s'y enregistre lui-meme (BeginPlay/EndPlay) :
 * aucune recherche couteuse (GetAllActorsOfClass) n'est necessaire en jeu, et aucun systeme ne
 * depend directement d'un autre au moment du chargement.
 */
UCLASS()
class PROJGAIA_API UGaiaEcosystemSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// --- Systemes ---
	void SetWorldGenerator(AGaiaWorldGenerator* InGenerator);
	void SetFloraManager(AGaiaFloraManager* InFlora);
	void SetEvolutionManager(AGaiaEvolutionManager* InEvolution);

	UFUNCTION(BlueprintPure, Category = "Gaia")
	AGaiaWorldGenerator* GetWorldGenerator() const;

	UFUNCTION(BlueprintPure, Category = "Gaia")
	AGaiaFloraManager* GetFloraManager() const;

	UFUNCTION(BlueprintPure, Category = "Gaia")
	AGaiaEvolutionManager* GetEvolutionManager() const;

	// --- Registres ---
	void RegisterCreature(AGaiaCreature* Creature);
	void UnregisterCreature(AGaiaCreature* Creature);
	void RegisterPlant(AGaiaPlant* Plant);
	void UnregisterPlant(AGaiaPlant* Plant);

	const TArray<TWeakObjectPtr<AGaiaCreature>>& GetCreatures() const { return Creatures; }
	const TArray<TWeakObjectPtr<AGaiaPlant>>& GetPlants() const { return Plants; }

	/** Plante comestible la plus proche dans un rayon (nullptr si aucune). */
	UFUNCTION(BlueprintCallable, Category = "Gaia")
	AGaiaPlant* FindNearestEdiblePlant(const FVector& Location, float Radius) const;

	/** Nombre de creatures vivantes d'une espece. */
	UFUNCTION(BlueprintPure, Category = "Gaia")
	int32 CountAliveCreatures(FName SpeciesId) const;

	/** Banque de mutations du jeu (celle du GameMode si c'est un AGaiaGameMode, sinon la banque par defaut). */
	TArray<FGaiaMutation> GetMutationPool() const;

private:
	TWeakObjectPtr<AGaiaWorldGenerator> WorldGenerator;
	TWeakObjectPtr<AGaiaFloraManager> FloraManager;
	TWeakObjectPtr<AGaiaEvolutionManager> EvolutionManager;

	TArray<TWeakObjectPtr<AGaiaCreature>> Creatures;
	TArray<TWeakObjectPtr<AGaiaPlant>> Plants;
};
