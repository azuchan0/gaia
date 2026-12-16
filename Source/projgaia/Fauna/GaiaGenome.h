// Projet GAIA - Partie 3 : genome (morphologie + poids du reseau de neurones) et operateurs genetiques.
#pragma once

#include "CoreMinimal.h"
#include "GaiaGenome.generated.h"

/**
 * Cerveau des creatures : perceptron multicouche 10 -> 6 -> 4 (tanh puis sigmoide).
 * Entrees normalisees dans [0,1], sorties = "envies" comportementales comparees par le controleur IA.
 */
namespace GaiaBrain
{
	enum EInput : int32
	{
		In_Energy,			// reserve d'energie (0 = affame)
		In_Health,			// points de vie
		In_LocalBiomass,	// nourriture vegetale sous les pattes (partie 2)
		In_FoodProximity,	// 1 = plante tout pres, 0 = rien en vue
		In_ThreatProximity,	// 1 = menace au contact
		In_ThreatPower,		// puissance relative de la menace (0.5 = egale)
		In_PreyProximity,	// 1 = proie au contact
		In_PreyPower,		// puissance relative de la proie
		In_Neighbors,		// densite de congeneres (troupeau)
		In_Bias,			// constante 1
		NumInputs
	};

	enum EOutput : int32
	{
		Out_Eat,	// envie de se nourrir
		Out_Flee,	// envie de fuir
		Out_Hunt,	// envie d'attaquer
		Out_Wander,	// envie d'errer / suivre le troupeau
		NumOutputs
	};

	constexpr int32 NumHidden = 6;
	constexpr int32 NumWeights = NumInputs * NumHidden + (NumHidden + 1) * NumOutputs;
}

/** Genome complet d'une creature : traits morphologiques + poids du reseau. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaGenome
{
	GENERATED_BODY()

	/** Poids du perceptron (GaiaBrain::NumWeights valeurs). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	TArray<float> Weights;

	/** Taille (echelle du corps) : plus gros = plus de PV et de degats, mais plus lent et plus gourmand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0.6, ClampMax = 1.8))
	float Size = 1.f;

	/** Facteur de vitesse : plus rapide = plus de depense d'energie. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0.6, ClampMax = 1.6))
	float Speed = 1.f;

	/** Agressivite : bonus de degats et propension a engager le combat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0, ClampMax = 1))
	float Aggression = 0.5f;

	/** Sociabilite : poids de l'alignement et de la cohesion des boids. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0, ClampMax = 1))
	float Sociability = 0.5f;

	/** Rayon de perception (facteur). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Genome", meta = (ClampMin = 0.5, ClampMax = 1.6))
	float Perception = 1.f;

	/** Numero de generation (0 = population initiale aleatoire). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	int32 Generation = 0;

	bool HasValidBrain() const { return Weights.Num() == GaiaBrain::NumWeights; }
};

/** Un genome archive avec le score obtenu par son porteur (pool de selection). */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaScoredGenome
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	FGaiaGenome Genome;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Genome")
	float Fitness = 0.f;
};

namespace GaiaGenetics
{
	/** Genome aleatoire (generation 0). */
	PROJGAIA_API FGaiaGenome MakeRandom(FRandomStream& Rng);

	/** Croisement uniforme des poids + moyenne ponderee aleatoire des traits. */
	PROJGAIA_API FGaiaGenome Crossover(const FGaiaGenome& A, const FGaiaGenome& B, FRandomStream& Rng);

	/** Mutation gaussienne : chaque gene a une probabilite Rate d'etre perturbe d'environ Strength. */
	PROJGAIA_API void Mutate(FGaiaGenome& G, float Rate, float Strength, FRandomStream& Rng);

	/** Selection par tournoi dans une archive de genomes notes. */
	PROJGAIA_API const FGaiaScoredGenome* TournamentSelect(const TArray<FGaiaScoredGenome>& Pool, int32 TournamentSize, FRandomStream& Rng);

	/** Propagation avant du reseau. */
	PROJGAIA_API void Think(const FGaiaGenome& G, const float* Inputs, float* Outputs);
}
