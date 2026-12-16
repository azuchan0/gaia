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

/** Evenement marquant de l'ecosysteme (journal affiche par le HUD). */
struct FGaiaEcoEvent
{
	float Time = 0.f;
	FString Text;
	/** Espece concernee (couleur de la ligne), NAME_None = evenement general. */
	FName Species;
	/** Importance : 0 courant (naissance), 1 notable (mutation, predation), 2 majeur (nouvelle generation, joueur). */
	int32 Importance = 0;
};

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

	// --- Journal ---
	/** Ajoute une ligne au journal de l'ecosysteme (les 60 dernieres sont conservees). */
	void PushEvent(const FString& Text, FName Species = NAME_None, int32 Importance = 0);

	/** Comme PushEvent, mais au plus une ligne par cle (ex. "Paturon.mutation") toutes les MinInterval secondes. */
	void PushEventThrottled(const FString& Text, FName Species, int32 Importance, FName ThrottleKey, float MinInterval);
	const TArray<FGaiaEcoEvent>& GetEvents() const { return Events; }

	/** Banque de mutations du jeu (celle du GameMode si c'est un AGaiaGameMode, sinon la banque par defaut). */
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
