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

UCLASS()
class PROJGAIA_API UGaiaThornsDamageType : public UDamageType
{
	GENERATED_BODY()
};

UCLASS()
class PROJGAIA_API UGaiaVenomDamageType : public UDamageType
{
	GENERATED_BODY()
};

UENUM(BlueprintType)
enum class EGaiaCommand : uint8
{
	None,
	MoveTo		UMETA(DisplayName = "Move to"),
	Interact	UMETA(DisplayName = "Interact (attack / eat)"),
	Steer		UMETA(DisplayName = "Free steering"),
	Graze		UMETA(DisplayName = "Graze")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGaiaOnCreatureDied, AGaiaCreature*, Creature, AActor*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGaiaOnCreatureLevelUp, AGaiaCreature*, Creature, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGaiaOnMutationApplied, AGaiaCreature*, Creature, const FGaiaMutation&, Mutation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGaiaOnHealthChanged, AGaiaCreature*, Creature, float, Health, float, MaxHealth);

UCLASS(Blueprintable)
class PROJGAIA_API AGaiaCreature : public ACharacter
{
	GENERATED_BODY()

public:
	AGaiaCreature();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identity")
	FName SpeciesId = TEXT("Creature");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identity")
	EGaiaDiet Diet = EGaiaDiet::Herbivore;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identity")
	FLinearColor BaseColor = FLinearColor(0.6f, 0.55f, 0.4f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Identity")
	FGaiaGenome Genome;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BaseMaxHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BaseDamage = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BaseSpeed = 420.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float AttackRange = 80.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float AttackCooldown = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BiteSize = 12.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float EatInterval = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BiomassFoodValue = 30.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BaseEnergyDrain = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float StarvationDamage = 4.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float XPPerFood = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float XPPerVictimLevel = 25.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float XPMultiplier = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gaia|Balancing")
	float BasePerceptionRadius = 1800.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	int32 Level = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float XP = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float XPToNextLevel = 40.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float Health = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float Energy = 80.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float MaxEnergy = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float Damage = 10.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float Armor = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float Regen = 0.5f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	float MoveSpeed = 420.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	TArray<FGaiaMutation> Mutations;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Gaia|State")
	TArray<EGaiaAbility> Abilities;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Gaia|State")
	EGaiaBehaviorState BehaviorState = EGaiaBehaviorState::Idle;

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

	float LastReproductionTime = -1000.f;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Events")
	FGaiaOnCreatureDied OnCreatureDied;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Events")
	FGaiaOnCreatureLevelUp OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Events")
	FGaiaOnMutationApplied OnMutationApplied;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Events")
	FGaiaOnHealthChanged OnHealthChanged;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Creature")
	void InitializeCreature(FName InSpeciesId, EGaiaDiet InDiet, const FGaiaGenome& InGenome, FLinearColor InColor, int32 StartLevel = 1);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Creature")
	void RecomputeStats(bool bRefill = false);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Orders")
	void CommandMoveTo(const FVector& Location);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Orders")
	void CommandInteract(AActor* Target);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Orders")
	void CommandSteer(const FVector& Direction, float SpeedScale = 1.f);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Orders")
	void CommandGraze();

	UFUNCTION(BlueprintCallable, Category = "Gaia|Orders")
	void StopCommand();

	UFUNCTION(BlueprintPure, Category = "Gaia|Orders")
	EGaiaCommand GetCommand() const { return Command; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Orders")
	AActor* GetCommandTarget() const { return CommandTarget.Get(); }

	UFUNCTION(BlueprintPure, Category = "Gaia|Orders")
	FVector GetMoveGoal() const { return MoveGoal; }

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

	UFUNCTION(BlueprintCallable, Category = "Gaia|Mutations")
	void ApplyMutation(const FGaiaMutation& Mutation);

	UFUNCTION(BlueprintCallable, Category = "Gaia|Mutations")
	TArray<FGaiaMutation> RollMutationChoices(int32 Count) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Mutations")
	bool HasAbility(EGaiaAbility Ability) const { return Abilities.Contains(Ability); }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	bool CanEatPlants() const { return Diet != EGaiaDiet::Carnivore; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	bool CanHunt() const { return Diet != EGaiaDiet::Herbivore; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetPowerRating() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetHealthRatio() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetEnergyRatio() const { return MaxEnergy > 0.f ? Energy / MaxEnergy : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetFitness() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetPerceptionRadius() const { return BasePerceptionRadius * Genome.Perception; }

	UFUNCTION(BlueprintPure, Category = "Gaia|Creature")
	float GetDetectability() const { return HasAbility(EGaiaAbility::Camouflage) ? 0.5f : 1.f; }

	float GetReach(const AActor* Other) const;

	AGaiaCreature* GetLastAttacker() const { return LastAttacker.Get(); }
	float GetTimeSinceAttacked() const;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintNativeEvent, Category = "Gaia|Mutations")
	void HandleLevelUp();
	virtual void HandleLevelUp_Implementation();

	UFUNCTION(BlueprintImplementableEvent, Category = "Gaia|Events")
	void OnAttackPerformed(AGaiaCreature* Target);

	UFUNCTION(BlueprintImplementableEvent, Category = "Gaia|Events")
	void OnFoodEaten(float Amount);

	virtual void Die(AActor* Killer);
	virtual FLinearColor GetRingColor() const;

	void RefreshColors();
	USceneComponent* GetSlotComponent(EGaiaMutationSlot Slot) const;
	bool IsBlockedByWater(const FVector& Direction) const;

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
