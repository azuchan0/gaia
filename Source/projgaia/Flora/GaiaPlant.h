// Projet GAIA - Partie 2 : plante generee par L-system, comestible par la faune.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "Core/GaiaEdible.h"
#include "GaiaPlant.generated.h"

class UProceduralMeshComponent;
class USphereComponent;
class UMaterialInterface;

/**
 * Une plante = mesh procedural issu d'un L-system + une reserve de nourriture (Growth).
 * - Elle grandit en continu, plus vite la ou l'automate cellulaire indique beaucoup de biomasse.
 * - Les herbivores la consomment via l'interface IGaiaEdible ; elle retrecit puis repousse.
 */
UCLASS(Blueprintable)
class PROJGAIA_API AGaiaPlant : public AActor, public IGaiaEdible
{
	GENERATED_BODY()

public:
	AGaiaPlant();

	/** Construit la plante. Appele par le FloraManager juste apres le spawn. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Plante")
	void InitPlant(const FGaiaPlantSpecies& InSpecies, int32 InSeed, UMaterialInterface* Material, float InitialGrowth);

	/** Multiplicateur de croissance fourni par l'automate (biomasse locale). */
	void SetGrowthMultiplier(float Multiplier) { GrowthMultiplier = Multiplier; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Plante")
	float GetGrowth() const { return Growth; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Plante")
	const FGaiaPlantSpecies& GetSpecies() const { return Species; }

	// IGaiaEdible
	virtual float Consume_Implementation(AActor* Eater, float RequestedAmount) override;
	virtual bool IsEdible_Implementation() const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Volume de selection (clic du joueur) et de portee pour manger. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plante")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plante")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plante")
	FGaiaPlantSpecies Species;

	/** 0 = broutee jusqu'a la souche, 1 = adulte. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Plante")
	float Growth = 1.f;

	/** Taille minimum affichee (la souche reste visible). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plante")
	float MinVisualScale = 0.2f;

private:
	void UpdateVisualScale();
	float GrowthMultiplier = 1.f;
};
