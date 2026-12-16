#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GaiaCreatureAIController.generated.h"

class AGaiaCreature;
class AGaiaPlant;

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaBoidsParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float NeighborRadius = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float SeparationRadius = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float SeparationWeight = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float AlignmentWeight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float CohesionWeight = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	float WanderWeight = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boids")
	int32 MaxNeighbors = 10;
};

UCLASS()
class PROJGAIA_API AGaiaCreatureAIController : public AAIController
{
	GENERATED_BODY()

public:
	AGaiaCreatureAIController();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|AI")
	FGaiaBoidsParams Boids;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|AI", meta = (ClampMin = 0.05))
	float ThinkInterval = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|AI")
	float AggroRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|AI", meta = (ClampMin = 1))
	float ScentRangeMultiplier = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|AI", meta = (ClampMin = 0, ClampMax = 1))
	float FleeHealthThreshold = 0.3f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|AI")
	TArray<float> LastBrainOutputs;

	void InitBrain();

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
