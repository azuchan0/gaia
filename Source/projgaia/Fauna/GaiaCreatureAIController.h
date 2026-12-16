// Projet GAIA - Partie 3 : controleur IA des creatures (Boids + reseau de neurones + regles de survie).
#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GaiaCreatureAIController.generated.h"

class AGaiaCreature;
class AGaiaPlant;

/** Parametres du comportement collectif (Craig Reynolds, 1987). */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaBoidsParams
{
	GENERATED_BODY()

	/** Rayon dans lequel les congeneres sont pris en compte. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float NeighborRadius = 1100.f;

	/** En dessous de cette distance, on s'ecarte (separation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float SeparationRadius = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float SeparationWeight = 1.6f;

	/** Alignement et cohesion sont multiplies par le gene Sociability. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float AlignmentWeight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float CohesionWeight = 0.9f;

	/** Poids de l'errance aleatoire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float WanderWeight = 0.5f;

	/** Nombre max de voisins evalues (performance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	int32 MaxNeighbors = 10;
};

/**
 * Cycle de decision (toutes les ThinkInterval secondes) :
 *  1. PERCEPTION : congeneres, menace la plus proche, proie la plus proche, plante, biomasse locale (partie 2).
 *  2. RESEAU DE NEURONES (genome) : 10 entrees -> 4 envies (manger, fuir, chasser, errer).
 *  3. REGLES DE SURVIE prioritaires (aggro / fuite) : fuir si PV bas, riposter si attaque, chasser si une proie
 *     affaiblie passe a portee d'aggro.
 *  4. ACTION CONTEXTUELLE : ordre envoye a la creature (attaque a portee, manger, brouter, deplacement).
 *  Le deplacement libre combine la direction voulue, les trois forces des boids et l'evitement de l'eau.
 */
UCLASS()
class PROJGAIA_API AGaiaCreatureAIController : public AAIController
{
	GENERATED_BODY()

public:
	AGaiaCreatureAIController();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|IA")
	FGaiaBoidsParams Boids;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|IA", meta = (ClampMin = 0.05))
	float ThinkInterval = 0.25f;

	/** Distance a laquelle un predateur affame engage automatiquement une proie (aggro). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|IA")
	float AggroRadius = 900.f;

	/** Une creature affamee sent proies et plantes a Perception x ce facteur (pistage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|IA", meta = (ClampMin = 1))
	float ScentRangeMultiplier = 5.f;

	/** En dessous de cette fraction de PV, la fuite devient prioritaire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|IA", meta = (ClampMin = 0, ClampMax = 1))
	float FleeHealthThreshold = 0.3f;

	/** Dernieres sorties du reseau (debug / HUD). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|IA")
	TArray<float> LastBrainOutputs;

	/** Prepare le cerveau sans posseder de creature (pilote automatique du joueur). */
	void InitBrain();

	/** Un cycle de decision pour une creature donnee : la sienne, ou celle du joueur en mode automatique. */
	void ThinkFor(AGaiaCreature* Self);

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	void Think();
	FVector ComputeBoidsForce(const AGaiaCreature* Self, const TArray<AGaiaCreature*>& Neighbors) const;
	FVector AvoidObstacles(const AGaiaCreature* Self, const FVector& Desired) const;

	float ThinkAccumulator = 0.f;
	FVector WanderDirection = FVector::ForwardVector;
	FRandomStream Rng;
};
