// Projet GAIA - Partie 2 : automates cellulaires (Lenia + Jeu de la Vie + contamination) et gestion des plantes.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "GaiaFloraManager.generated.h"

class AGaiaWorldGenerator;
class AGaiaPlant;
class UMaterialInterface;

/** REGLE 1 - "Mousse-mere" : automate continu de type Lenia (Bert Chan). */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaLeniaParams
{
	GENERATED_BODY()

	/** VOISINAGE : rayon du noyau annulaire, en cellules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 2, ClampMax = 10))
	int32 KernelRadius = 5;

	/** Centre de la fonction de croissance : densite de voisinage "ideale". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0.01, ClampMax = 0.6))
	float Mu = 0.2f;

	/** Largeur de la fonction de croissance : tolerance autour de Mu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0.005, ClampMax = 0.2))
	float Sigma = 0.045f;

	/** Pas de temps d'integration (TAUX DE CROISSANCE de l'automate). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0.01, ClampMax = 0.5))
	float Dt = 0.15f;

	/** Couplage avec le monde : l'humidite du terrain decale Mu (sec = il faut plus de voisins pour croitre). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0, ClampMax = 0.3))
	float HumidityInfluence = 0.08f;

	/** Bonus de croissance apporte par les nutriments (decomposition, dejections, carcasses). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0, ClampMax = 3))
	float NutrientBoost = 0.8f;

	/** Probabilite par cellule et par pas qu'une spore apporte par le vent ensemence une zone (regeneration). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lenia", meta = (ClampMin = 0, ClampMax = 0.01))
	float SporeChance = 0.0004f;
};

/** REGLE 2 - "Mycelium" : variante du Jeu de la Vie de Conway, conditionnee par l'humidite. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaLifeParams
{
	GENERATED_BODY()

	/** SEUILS DE NAISSANCE : nombre de voisins vivants (voisinage de Moore) pour qu'une cellule naisse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 BirthMin = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 BirthMax = 3;

	/** SEUILS DE SURVIE. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 SurviveMin = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 8))
	int32 SurviveMax = 4;

	/** Humidite minimum pour qu'une cellule puisse naitre (couplage avec la carte d'humidite de la partie 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 1))
	float MinHumidity = 0.55f;

	/** Le mycelium est evalue tous les N pas de Lenia (dynamique plus lente). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 1, ClampMax = 20))
	int32 StepEvery = 4;

	/** CONTAMINATION : vitesse a laquelle le mycelium decompose la mousse sous lui. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 2))
	float MossContamination = 0.4f;

	/** Nutriments liberes quand une cellule de mycelium meurt (boucle de recyclage gaienne). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mycelium", meta = (ClampMin = 0, ClampMax = 1))
	float DecompositionNutrient = 0.35f;
};

/** REGLE 3 - "Corail" : automate stochastique de propagation / blanchissement sur les recifs. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaCoralParams
{
	GENERATED_BODY()

	/** Probabilite de colonisation, multipliee par la proportion de voisins vivants. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Corail", meta = (ClampMin = 0, ClampMax = 1))
	float SpreadRate = 0.35f;

	/** Probabilite de mort (blanchissement) par pas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Corail", meta = (ClampMin = 0, ClampMax = 1))
	float DeathRate = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Corail", meta = (ClampMin = 1, ClampMax = 20))
	int32 StepEvery = 2;
};

/**
 * Gere la vie vegetale :
 *  - trois automates cellulaires superposes sur la grille du terrain (Lenia continu, Life discret, corail stochastique),
 *    modules par l'humidite et le biome issus de la partie 1, peints en direct sur le terrain ;
 *  - une carte de biomasse (nourriture) consommee par la faune de la partie 3, qui en retour la fertilise ;
 *  - les plantes L-system : placement initial par biome, croissance modulee par la biomasse, dispersion des graines.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Gaia Flora Manager"))
class PROJGAIA_API AGaiaFloraManager : public AActor
{
	GENERATED_BODY()

public:
	AGaiaFloraManager();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automates")
	FGaiaLeniaParams Lenia;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automates")
	FGaiaLifeParams Mycelium;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automates")
	FGaiaCoralParams Coral;

	/** Secondes entre deux pas de simulation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automates", meta = (ClampMin = 0.03))
	float StepInterval = 0.2f;

	/** Peint les automates sur le terrain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Automates")
	bool bPaintTerrain = true;

	/** Especes L-system (modifiables dans un Blueprint enfant). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plantes")
	TArray<FGaiaPlantSpecies> Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plantes")
	TSubclassOf<AGaiaPlant> PlantClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plantes")
	TObjectPtr<UMaterialInterface> PlantMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plantes", meta = (ClampMin = 0))
	int32 MaxPlants = 160;

	/** Secondes entre deux tentatives de dispersion de graines. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Plantes", meta = (ClampMin = 0.1))
	float SeedDispersalInterval = 2.f;

	// --- Cycle de vie ---

	/** Construit les grilles a partir du monde genere et place les plantes. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Flore")
	void InitializeFromWorld(AGaiaWorldGenerator* InWorld, int32 Seed);

	/** Detruit les plantes et vide les grilles (avant une regeneration du monde). */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Flore")
	void ClearAll();

	// --- Interface avec la faune (partie 3) ---

	/** Biomasse comestible [0..~1.5] a une position. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Flore")
	float GetBiomassAt(const FVector& Location) const;

	/** Direction (2D, normalisee ou nulle) vers la biomasse la plus riche autour d'une position. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Flore")
	FVector GetBiomassGradient(const FVector& Location, int32 SampleRadiusCells = 3) const;

	/** Broute la biomasse des cellules autour de Location. Retourne la quantite obtenue. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Flore")
	float ConsumeBiomass(const FVector& Location, float Amount);

	/** Ajoute des nutriments (dejections, carcasse) : accelere la repousse locale de la mousse. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Flore")
	void Fertilize(const FVector& Location, float Amount);

	UFUNCTION(BlueprintPure, Category = "Gaia|Flore")
	float GetTotalBiomass() const { return TotalBiomass; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Flore")
	int32 GetPlantCount() const;

	/** Exporte la carte de biomasse et les etats des automates dans Saved/Gaia/Flora. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportBiomassMap() const;

	/** Exporte un specimen adulte de chaque espece L-system en .obj (couleurs par sommet)
	 *  dans Saved/Gaia/Flora/Meshes : ces fichiers deviennent les meshs de vegetation SM_Gaia_Plant_*. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportSpeciesMeshes() const;

	/** Statistiques lisibles pour le HUD. */
	FString GetDescription() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	int32 Idx(int32 X, int32 Y) const { return Y * Res + X; }
	bool InBounds(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Res && Y < Res; }

	void BuildKernel();
	void StepLenia();
	void StepMycelium();
	void StepCoral();
	void UpdateBiomassAndOverlay();
	void UpdatePlants();
	void SeedPatch(TArray<float>& Grid, int32 CX, int32 CY, int32 Radius, float MaxValue);
	AGaiaPlant* SpawnPlant(int32 SpeciesIndex, const FVector& Location, float InitialGrowth);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AGaiaPlant>> Plants;

	TWeakObjectPtr<AGaiaWorldGenerator> WorldGen;
	FRandomStream Rng;
	int32 Res = 0;
	int32 StepCount = 0;
	float StepAccumulator = 0.f;
	float DispersalAccumulator = 0.f;
	float TotalBiomass = 0.f;

	TArray<float> Moss, MossNext;		// Lenia [0,1]
	TArray<uint8> Fungus, FungusNext;	// Life {0,1}
	TArray<uint8> CoralCells, CoralNext;// corail {0,1}
	TArray<float> Nutrients;			// [0,1]
	TArray<float> MossSuitability;		// -1..1 selon le biome
	TArray<float> Humidity;				// copie de la carte de la partie 1
	TArray<uint8> IsReef;
	TArray<float> Biomass;
	TArray<FLinearColor> Overlay;

	struct FKernelTap { int32 DX; int32 DY; float W; };
	TArray<FKernelTap> Kernel;
};
