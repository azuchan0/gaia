// Projet GAIA - Partie 3 : implementation du controleur IA.
#include "Fauna/GaiaCreatureAIController.h"

#include "Core/GaiaEcosystemSubsystem.h"
#include "Fauna/GaiaCreature.h"
#include "Fauna/GaiaGenome.h"
#include "Flora/GaiaFloraManager.h"
#include "Flora/GaiaPlant.h"
#include "World/GaiaWorldGenerator.h"

AGaiaCreatureAIController::AGaiaCreatureAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = false;
}

void AGaiaCreatureAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	InitBrain();
}

void AGaiaCreatureAIController::InitBrain()
{
	Rng.Initialize(FMath::Rand());
	WanderDirection = FVector(Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
	ThinkAccumulator = Rng.FRand() * ThinkInterval; // desynchronise les reflexions des creatures
	LastBrainOutputs.Init(0.f, GaiaBrain::NumOutputs);
}

void AGaiaCreatureAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ThinkAccumulator += DeltaSeconds;
	if (ThinkAccumulator >= ThinkInterval)
	{
		ThinkAccumulator = 0.f;
		Think();
	}
}

FVector AGaiaCreatureAIController::ComputeBoidsForce(const AGaiaCreature* Self, const TArray<AGaiaCreature*>& Neighbors) const
{
	if (Neighbors.Num() == 0)
	{
		return FVector::ZeroVector;
	}
	const FVector Location = Self->GetActorLocation();
	FVector Separation = FVector::ZeroVector;
	FVector Alignment = FVector::ZeroVector;
	FVector Centroid = FVector::ZeroVector;

	for (const AGaiaCreature* N : Neighbors)
	{
		const FVector Offset = (Location - N->GetActorLocation()) * FVector(1, 1, 0);
		const float Dist = Offset.Size();
		// SEPARATION : repulsion d'autant plus forte que le voisin est proche.
		if (Dist < Boids.SeparationRadius && Dist > KINDA_SMALL_NUMBER)
		{
			Separation += Offset / Dist * (1.f - Dist / Boids.SeparationRadius);
		}
		// ALIGNEMENT : moyenne des vitesses.
		Alignment += N->GetVelocity().GetSafeNormal2D();
		// COHESION : barycentre du groupe.
		Centroid += N->GetActorLocation();
	}
	Centroid /= Neighbors.Num();
	const FVector Cohesion = (Centroid - Location).GetSafeNormal2D();
	Alignment = Alignment.GetSafeNormal2D();

	const float Social = Self->Genome.Sociability;
	return Separation * Boids.SeparationWeight
		+ Alignment * Boids.AlignmentWeight * Social
		+ Cohesion * Boids.CohesionWeight * Social;
}

FVector AGaiaCreatureAIController::AvoidObstacles(const AGaiaCreature* Self, const FVector& Desired) const
{
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	FVector Dir = Desired.GetSafeNormal2D();
	if (!Gen || Dir.IsNearlyZero())
	{
		return Dir;
	}
	const FVector Location = Self->GetActorLocation();

	// Bord du monde : on revient vers le centre.
	if (!Gen->IsInsideWorld(Location, 1500.f))
	{
		Dir = (Dir + (Gen->GetWorldCenter() - Location).GetSafeNormal2D() * 2.f).GetSafeNormal2D();
	}

	const bool bCanSwim = Self->HasAbility(EGaiaAbility::Swim);
	auto IsFree = [&](const FVector& D)
	{
		const FVector Probe = Location + D * 450.f;
		return Gen->IsInsideWorld(Probe, 400.f) && (bCanSwim || !Gen->IsWaterAt(Probe));
	};
	if (IsFree(Dir))
	{
		return Dir;
	}
	// Balayage d'angles alternes pour contourner l'eau.
	static const float Angles[] = { 35.f, -35.f, 70.f, -70.f, 110.f, -110.f, 150.f, -150.f, 180.f };
	for (const float A : Angles)
	{
		const FVector Candidate = Dir.RotateAngleAxis(A, FVector::UpVector);
		if (IsFree(Candidate))
		{
			return Candidate;
		}
	}
	return FVector::ZeroVector;
}

void AGaiaCreatureAIController::Think()
{
	ThinkFor(Cast<AGaiaCreature>(GetPawn()));
}

void AGaiaCreatureAIController::ThinkFor(AGaiaCreature* Self)
{
	if (!Self || Self->IsDead())
	{
		return;
	}
	UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco)
	{
		return;
	}
	const AGaiaFloraManager* Flora = Eco->GetFloraManager();
	const FVector Location = Self->GetActorLocation();
	const float Perception = Self->GetPerceptionRadius();
	const float MyPower = FMath::Max(Self->GetPowerRating(), 0.01f);

	// ------------------------------------------------------------------ 1. PERCEPTION
	TArray<AGaiaCreature*> Neighbors;
	AGaiaCreature* Threat = nullptr;
	AGaiaCreature* Prey = nullptr;
	float ThreatDist = TNumericLimits<float>::Max();
	float PreyDist = TNumericLimits<float>::Max();
	AGaiaCreature* Attacker = Self->GetLastAttacker();
	const bool bRecentlyAttacked = Attacker && !Attacker->IsDead() && Self->GetTimeSinceAttacked() < 6.f;

	for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
	{
		AGaiaCreature* Other = Ptr.Get();
		if (!Other || Other == Self || Other->IsDead())
		{
			continue;
		}
		const float Dist = FVector::Dist2D(Location, Other->GetActorLocation());
		if (Other->SpeciesId == Self->SpeciesId)
		{
			if (Dist < Boids.NeighborRadius && Neighbors.Num() < Boids.MaxNeighbors)
			{
				Neighbors.Add(Other);
			}
			continue;
		}
		if (Dist > Perception * Other->GetDetectability())
		{
			continue;
		}
		const float OtherPower = Other->GetPowerRating();
		const bool bIsThreat = (Other->CanHunt() && OtherPower >= MyPower * 0.7f) || (bRecentlyAttacked && Other == Attacker);
		if (bIsThreat && Dist < ThreatDist)
		{
			Threat = Other;
			ThreatDist = Dist;
		}
		if (Self->CanHunt() && OtherPower <= MyPower * 1.3f && Dist < PreyDist)
		{
			Prey = Other;
			PreyDist = Dist;
		}
	}

	// Odorat : une creature affamee sent sa nourriture de beaucoup plus loin qu'elle ne la voit.
	const bool bHungry = Self->GetEnergyRatio() < 0.6f;
	const float ScentRadius = Perception * ScentRangeMultiplier;
	AGaiaCreature* ScentPrey = nullptr;
	if (bHungry && Self->CanHunt() && !Prey)
	{
		float BestScent = ScentRadius;
		for (const TWeakObjectPtr<AGaiaCreature>& Ptr : Eco->GetCreatures())
		{
			AGaiaCreature* Other = Ptr.Get();
			if (Other && Other != Self && !Other->IsDead() && Other->SpeciesId != Self->SpeciesId && Other->GetPowerRating() <= MyPower * 1.3f)
			{
				const float Dist = FVector::Dist2D(Location, Other->GetActorLocation());
				if (Dist < BestScent) { BestScent = Dist; ScentPrey = Other; }
			}
		}
	}

	AGaiaPlant* Plant = Self->CanEatPlants() ? Eco->FindNearestEdiblePlant(Location, bHungry ? ScentRadius : Perception) : nullptr;
	const float PlantDist = Plant ? FVector::Dist2D(Location, Plant->GetActorLocation()) : TNumericLimits<float>::Max();
	const float LocalBiomass = (Flora && Self->CanEatPlants()) ? FMath::Clamp(Flora->GetBiomassAt(Location), 0.f, 1.f) : 0.f;

	// ------------------------------------------------------------------ 2. RESEAU DE NEURONES
	using namespace GaiaBrain;
	float Inputs[NumInputs];
	float Outputs[NumOutputs];
	const float ThreatPower = Threat ? Threat->GetPowerRating() : 0.f;
	const float PreyPower = Prey ? Prey->GetPowerRating() : 0.f;
	Inputs[In_Energy] = Self->GetEnergyRatio();
	Inputs[In_Health] = Self->GetHealthRatio();
	Inputs[In_LocalBiomass] = LocalBiomass;
	Inputs[In_FoodProximity] = Plant ? 1.f - PlantDist / Perception : LocalBiomass * 0.5f;
	Inputs[In_ThreatProximity] = Threat ? 1.f - ThreatDist / Perception : 0.f;
	Inputs[In_ThreatPower] = Threat ? ThreatPower / (ThreatPower + MyPower) : 0.f;
	Inputs[In_PreyProximity] = Prey ? 1.f - PreyDist / Perception : 0.f;
	Inputs[In_PreyPower] = Prey ? PreyPower / (PreyPower + MyPower) : 0.f;
	Inputs[In_Neighbors] = static_cast<float>(Neighbors.Num()) / FMath::Max(1, Boids.MaxNeighbors);
	Inputs[In_Bias] = 1.f;
	GaiaGenetics::Think(Self->Genome, Inputs, Outputs);
	for (int32 o = 0; o < NumOutputs; ++o) { LastBrainOutputs[o] = Outputs[o]; }

	const float Hunger = 1.3f - Self->GetEnergyRatio();
	const bool bHasFood = Plant != nullptr || LocalBiomass > 0.15f || (Flora && Self->CanEatPlants());
	float ScoreEat = bHasFood ? Outputs[Out_Eat] * Hunger : -1.f;
	float ScoreFlee = Threat ? Outputs[Out_Flee] * Inputs[In_ThreatProximity] * (0.5f + Inputs[In_ThreatPower]) * 1.5f : -1.f;
	float ScoreHunt = Prey ? Outputs[Out_Hunt] * Inputs[In_PreyProximity] * Hunger * (0.5f + Self->Genome.Aggression) : -1.f;
	float ScoreWander = Outputs[Out_Wander] * 0.5f + 0.1f;

	enum class EDecision { Eat, Flee, Hunt, Wander };
	EDecision Decision = EDecision::Wander;
	float Best = ScoreWander;
	if (ScoreEat > Best) { Best = ScoreEat; Decision = EDecision::Eat; }
	if (ScoreFlee > Best) { Best = ScoreFlee; Decision = EDecision::Flee; }
	if (ScoreHunt > Best) { Best = ScoreHunt; Decision = EDecision::Hunt; }

	// ------------------------------------------------------------------ 3. REGLES DE SURVIE (aggro / fuite)
	AGaiaCreature* HuntTarget = Prey;
	if (Threat && (Self->GetHealthRatio() < FleeHealthThreshold || ThreatPower > MyPower * 2.f) && ThreatDist < Perception * 0.6f)
	{
		Decision = EDecision::Flee; // fuir est la meilleure option
	}
	else if (bRecentlyAttacked && Attacker->GetPowerRating() <= MyPower * 1.2f)
	{
		Decision = EDecision::Hunt; // riposte
		HuntTarget = Attacker;
	}
	else if (Prey && Self->CanHunt() && PreyDist < AggroRadius && Self->GetEnergyRatio() < 0.75f)
	{
		Decision = EDecision::Hunt; // aggro : proie a portee
	}
	else if (Self->GetEnergyRatio() < 0.25f && bHasFood && Decision != EDecision::Flee)
	{
		Decision = EDecision::Eat; // faim critique
	}

	// Pistage : un predateur affame sans proie visible suit l'odeur de la plus proche.
	if (Decision == EDecision::Wander && ScentPrey)
	{
		const FVector Track = (ScentPrey->GetActorLocation() - Location).GetSafeNormal2D();
		Self->CommandSteer(AvoidObstacles(Self, Track * 2.f + ComputeBoidsForce(Self, Neighbors) * 0.5f), 0.9f);
		Self->BehaviorState = EGaiaBehaviorState::Hunt;
		return;
	}

	// ------------------------------------------------------------------ 4. ACTION CONTEXTUELLE
	const FVector BoidsForce = ComputeBoidsForce(Self, Neighbors);
	switch (Decision)
	{
	case EDecision::Flee:
	{
		const FVector Away = (Location - Threat->GetActorLocation()).GetSafeNormal2D();
		Self->CommandSteer(AvoidObstacles(Self, Away * 2.f + BoidsForce * 0.5f), 1.1f);
		Self->BehaviorState = EGaiaBehaviorState::Flee;
		break;
	}
	case EDecision::Hunt:
		if (HuntTarget && Self->GetCommandTarget() != HuntTarget)
		{
			Self->CommandInteract(HuntTarget);
		}
		Self->BehaviorState = EGaiaBehaviorState::Hunt;
		break;
	case EDecision::Eat:
		if (LocalBiomass > 0.3f && PlantDist > 600.f)
		{
			if (Self->GetCommand() != EGaiaCommand::Graze) { Self->CommandGraze(); }
			Self->BehaviorState = EGaiaBehaviorState::Eat;
		}
		else if (Plant)
		{
			if (Self->GetCommandTarget() != Plant) { Self->CommandInteract(Plant); }
			Self->BehaviorState = PlantDist <= Self->GetReach(Plant) ? EGaiaBehaviorState::Eat : EGaiaBehaviorState::SeekFood;
		}
		else
		{
			// Remonter le gradient de biomasse de l'automate cellulaire.
			const FVector Gradient = Flora ? Flora->GetBiomassGradient(Location, 4) : FVector::ZeroVector;
			Self->CommandSteer(AvoidObstacles(Self, Gradient * 2.f + BoidsForce + WanderDirection * 0.3f), 0.8f);
			Self->BehaviorState = EGaiaBehaviorState::SeekFood;
		}
		break;
	default:
	{
		WanderDirection = WanderDirection.RotateAngleAxis(Rng.FRandRange(-35.f, 35.f), FVector::UpVector);
		const FVector Gradient = (Flora && Self->CanEatPlants()) ? Flora->GetBiomassGradient(Location, 3) * 0.6f : FVector::ZeroVector;
		const FVector Dir = AvoidObstacles(Self, BoidsForce + WanderDirection * Boids.WanderWeight + Gradient);
		if (Dir.IsNearlyZero())
		{
			Self->StopCommand();
			Self->BehaviorState = EGaiaBehaviorState::Idle;
		}
		else
		{
			Self->CommandSteer(Dir, 0.55f);
			Self->BehaviorState = EGaiaBehaviorState::Wander;
		}
		break;
	}
	}
}
