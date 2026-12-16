#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "Core/GaiaEdible.h"
#include "GaiaPlant.generated.h"

class UProceduralMeshComponent;
class USphereComponent;
class UMaterialInterface;

UCLASS(Blueprintable)
class PROJGAIA_API AGaiaPlant : public AActor, public IGaiaEdible
{
	GENERATED_BODY()

public:
	AGaiaPlant();

	UFUNCTION(BlueprintCallable, Category = "Gaia|Plant")
	void InitPlant(const FGaiaPlantSpecies& InSpecies, int32 InSeed, UMaterialInterface* Material, float InitialGrowth);

	void SetGrowthMultiplier(float Multiplier) { GrowthMultiplier = Multiplier; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Plant")
	float GetGrowth() const { return Growth; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Plant")
	const FGaiaPlantSpecies& GetSpecies() const { return Species; }

	virtual float Consume_Implementation(AActor* Eater, float RequestedAmount) override;
	virtual bool IsEdible_Implementation() const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plant")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plant")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plant")
	FGaiaPlantSpecies Species;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plant")
	float Growth = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plant")
	float MinVisualScale = 0.2f;

private:
	void UpdateVisualScale();
	float GrowthMultiplier = 1.f;
};
