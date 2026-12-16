// Projet GAIA - Partie 3 : classe parente de toutes les creatures (PNJ et joueur).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Core/GaiaTypes.h"
#include "Fauna/GaiaGenome.h"
#include "GaiaCreature.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;

/** Degats renvoyes par les epines (ne sont pas renvoyes a leur tour). */
UCLASS()
class PROJGAIA_API UGaiaThornsDamageType : public UDamageType
{
	GENERATED_BODY()
};

/** Degats du venin (sur la duree). */
UCLASS()
class PROJGAIA_API UGaiaVenomDamageType : public UDamageType
{
	GENERATED_BODY()
};

/** Ordre courant donne a la creature (par le joueur ou par son controleur IA). */
UENUM(BlueprintType)
enum class EGaiaCommand : uint8
{
	None,
	MoveTo		UMETA(DisplayName = "Aller a"),
	Interact	UMETA(DisplayName = "Interagir (attaquer / manger)"),
	Steer		UMETA(DisplayName = "Direction libre"),
	Graze		UMETA(DisplayName = "Brouter")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGaiaOnCreatureDied, AGaiaCreature*, Creature, AActor*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGaiaOnCreatureLevelUp, AGaiaCreature*, Creature, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGaiaOnMutationApplied, AGaiaCreature*, Creature, const FGaiaMutation&, Mutation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGaiaOnHealthChanged, AGaiaCreature*, Creature, float, Health, float, MaxHealth);

/**
 * Creature de l'ecosysteme.
 *
 * Architecture :
 *  - Le corps est un "rig commun" de formes simples avec des emplacements (tete, dos, queue, pattes, corps)
 *    sur lesquels se greffent les morceaux de mesh des mutations (systeme modulaire facon Spore).
 *  - Les CONTROLEURS (joueur ou IA) ne font que donner des ordres (CommandMoveTo / CommandInteract / ...).
 *    La creature execute l'ordre et declenche l'action contextuelle (attaque a portee, manger a portee) :
 *    le joueur et les PNJ partagent exactement la meme logique.
 *  - Experience : manger et tuer rapportent de l'XP ; chaque niveau debloque une mutation semi-aleatoire.
 *  - Les evenements (mort, niveau, mutation, PV) sont diffuses par delegates : HUD, gestionnaire d'evolution
 *    et Blueprints s'y abonnent sans couplage direct.
 */
UCLASS(Blueprintable)
class PROJGAIA_API AGaiaCreature : public ACharacter
{
	GENERATED_BODY()

public:
	AGaiaCreature();

	// ---------------------------------------------------------------- Identite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identite")
	FName SpeciesId = TEXT("Creature");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identite")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identite")
	EGaiaDiet Diet = EGaiaDiet::Herbivore;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identite")
	FLinearColor BaseColor = FLinearColor(0.6f, 0.55f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identite")
	FGaiaGenome Genome;

	// ---------------------------------------------------------------- Stats de base (equilibrage)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BaseMaxHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BaseDamage = 10.f;

	/** Vitesse de marche de base (cm/s), multipliee par le gene Speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BaseSpeed = 420.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float AttackRange = 80.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float AttackCooldown = 1.2f;

	/** Nourriture prelevee par bouchee sur une plante. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BiteSize = 12.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float EatInterval = 0.8f;

	/** Nourriture obtenue par unite de biomasse broutee sur l'automate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BiomassFoodValue = 30.f;

	/** Energie perdue par seconde (metabolisme de base). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BaseEnergyDrain = 0.8f;

	/** Degats par seconde subis quand l'energie est a zero. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float StarvationDamage = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float XPPerFood = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float XPPerVictimLevel = 25.f;

	/** Multiplicateur d'XP (le joueur evolue plus vite que les PNJ). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float XPMultiplier = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Equilibrage")
	float BasePerceptionRadius = 1800.f;

	// ---------------------------------------------------------------- Etat courant
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	int32 Level = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float XP = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float XPToNextLevel = 40.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float Health = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float Energy = 80.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float MaxEnergy = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float Damage = 10.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float Armor = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float Regen = 0.5f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	float MoveSpeed = 420.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	TArray<FGaiaMutation> Mutations;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Etat")
	TArray<EGaiaAbility> Abilities;

	/** Etat comportemental (affiche par le HUD). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Gaia|Etat")
	EGaiaBehaviorState BehaviorState = EGaiaBehaviorState::Idle;

	// ---------------------------------------------------------------- Statistiques de vie (fitness)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Fitness")
	float TimeAlive = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Fitness")
	float FoodEaten = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Fitness")
	int32 Kills = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Fitness")
	int32 Offspring = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Fitness")
	float DamageTaken = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|Fitness")
	float DistanceTravelled = 0.f;

	/** Instant (temps du monde) de la derniere reproduction. */
	float LastReproductionTime = -1000.f;

	// ---------------------------------------------------------------- Evenements
	UPROPERTY(BlueprintAssignable, Category = "Gaia|Evenements")
	FGaiaOnCreatureDied OnCreatureDied;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Evenements")
	FGaiaOnCreatureLevelUp OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Evenements")
	FGaiaOnMutationApplied OnMutationApplied;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Evenements")
	FGaiaOnHealthChanged OnHealthChanged;

	// ---------------------------------------------------------------- Initialisation
	/** A appeler par le spawner (de preference entre SpawnActorDeferred et FinishSpawning). */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Creature")
	void InitializeCreature(FName InSpeciesId, EGaiaDiet InDiet, const FGaiaGenome& InGenome, FLinearColor InColor, int32 StartLevel = 1);

	/** Recalcule toutes les stats (genome + niveau + mutations). */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Creature")
	void RecomputeStats(bool bRefill = false);

	// ---------------------------------------------------------------- Ordres
	UFUNCTION(BlueprintCallable, Category = "Gaia|Ordres")
	void CommandMoveTo(const FVector& Location);

	/** Attaque une creature ou mange une plante selon le type de la cible. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Ordres")
	void CommandInteract(AActor* Target);

	/** Deplacement libre dans une direction (utilise par l'IA : boids, fuite...). */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Ordres")
	void CommandSteer(const FVector& Direction, float SpeedScale = 1.f);

	/** Brouter la biomasse de l'automate cellulaire sur place. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Ordres")
	void CommandGraze();

	UFUNCTION(BlueprintCallable, Category = "Gaia|Ordres")
	void StopCommand();

	UFUNCTION(BlueprintPure, Category = "Gaia|Ordres")
	EGaiaCommand GetCommand() const { return Command; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Ordres")
	AActor* GetCommandTarget() const { return CommandTarget.Get(); }

	UFUNCTION(BlueprintPure, Category = "Gaia|Ordres")
	FVector GetMoveGoal() const { return MoveGoal; }

	// ---------------------------------------------------------------- Actions
	UFUNCTION(BlueprintCallable, Category = "Gaia|Actions")
	bool TryAttack(AGaiaCreature* Target);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Actions")
	bool TryEat(AActor* Food);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Actions")
	bool TryGraze();

	UFUNCTION(BlueprintCallable, Category = "Gaia|Actions")
	void AddFood(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Actions")
	void GainXP(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Actions")
	void ApplyVenom(float DamagePerSecond, float Duration, AController* VenomInstigator);

	// ---------------------------------------------------------------- Mutations
	/** Applique une mutation (remplace celle du meme emplacement) et greffe ses morceaux de mesh. */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Mutations")
	void ApplyMutation(const FGaiaMutation& Mutation);

	/**
	 * Tirage SEMI-ALEATOIRE de mutations : chaque famille est ponderee par le style de jeu
	 * (tuer -> offensif, encaisser -> defensif, parcourir -> mobilite, manger -> symbiose).
	 */
	UFUNCTION(BlueprintCallable, Category = "Gaia|Mutations")
	TArray<FGaiaMutation> RollMutationChoices(int32 Count) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Mutations")
	bool HasAbility(EGaiaAbility Ability) const { return Abilities.Contains(Ability); }

	// ---------------------------------------------------------------- Requetes
	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	bool CanEatPlants() const { return Diet != EGaiaDiet::Carnivore; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	bool CanHunt() const { return Diet != EGaiaDiet::Herbivore; }

	/** Estimation de la force de combat (comparaison menace / proie, alerte "DANGER" du HUD). */
	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetPowerRating() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetHealthRatio() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetEnergyRatio() const { return MaxEnergy > 0.f ? Energy / MaxEnergy : 0.f; }

	/** Score d'adaptation : survie + alimentation + chasse + descendance. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetFitness() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetPerceptionRadius() const { return BasePerceptionRadius * Genome.Perception; }

	/** Facteur applique a la distance de detection de cette creature par les autres (camouflage). */
	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetDetectability() const { return HasAbility(EGaiaAbility::Camouflage) ? 0.5f : 1.f; }

	/** Distance (2D) a laquelle on peut toucher / manger Other. */
	float GetReach(const AActor* Other) const;

	AGaiaCreature* GetLastAttacker() const { return LastAttacker.Get(); }
	float GetTimeSinceAttacked() const;

	// AActor
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Montee de niveau : les PNJ choisissent seuls ; le joueur (classe enfant) se voit proposer 3 choix. */
	UFUNCTION(BlueprintNativeEvent, Category = "Gaia|Mutations")
	void HandleLevelUp();
	virtual void HandleLevelUp_Implementation();

	/** Hooks pour les Blueprints enfants (effets, sons...). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Gaia|Evenements")
	void OnAttackPerformed(AGaiaCreature* Target);

	UFUNCTION(BlueprintImplementableEvent, Category = "Gaia|Evenements")
	void OnFoodEaten(float Amount);

	virtual void Die(AActor* Killer);
	virtual FLinearColor GetRingColor() const;

	void RefreshColors();
	USceneComponent* GetSlotComponent(EGaiaMutationSlot Slot) const;
	bool IsBlockedByWater(const FVector& Direction) const;

	// ---------------------------------------------------------------- Composants du rig commun
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<UStaticMeshComponent> EyeLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<UStaticMeshComponent> EyeRight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TArray<TObjectPtr<UStaticMeshComponent>> LegMeshes;

	/** Anneau au sol colore selon le regime (vert herbivore, rouge carnivore, orange omnivore, cyan joueur). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<UStaticMeshComponent> DietRing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<USceneComponent> SlotHead;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<USceneComponent> SlotBack;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<USceneComponent> SlotTail;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<USceneComponent> SlotLegs;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<USceneComponent> SlotBody;

	/** Materiau des formes simples ; doit exposer un parametre vectoriel "Color". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Rig")
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> MutationMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

private:
	void TickCommand(float DeltaSeconds);
	void TickMetabolism(float DeltaSeconds);
	void FaceTowards(const FVector& Location);
	/** Remplace les formes du rig par le kit modulaire (Content/Gaia/Meshes/Creatures) et le materiau du projet s'ils existent. */
	void ApplyProjectAssets();

	UStaticMeshComponent* CreateShape(const FName& Name, UStaticMesh* ShapeMesh, USceneComponent* Parent, const FVector& Location, const FVector& Scale);

	EGaiaCommand Command = EGaiaCommand::None;
	FVector MoveGoal = FVector::ZeroVector;
	FVector SteerDirection = FVector::ZeroVector;
	float SteerSpeedScale = 1.f;
	TWeakObjectPtr<AActor> CommandTarget;

	TWeakObjectPtr<AGaiaCreature> LastAttacker;
	float LastAttackedTime = -1000.f;
	float LastAttackTime = -1000.f;
	float LastEatTime = -1000.f;

	float VenomDPS = 0.f;
	float VenomTimeLeft = 0.f;
	float VenomTickAccumulator = 0.f;
	TWeakObjectPtr<AController> VenomSource;

	float AttackAnimTime = 0.f;
	float DeathTime = 0.f;
	FVector LastLocation = FVector::ZeroVector;
	bool bDead = false;
};
