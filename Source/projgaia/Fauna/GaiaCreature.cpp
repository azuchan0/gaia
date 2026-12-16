// Projet GAIA - Partie 3 : implementation de la creature.
#include "Fauna/GaiaCreature.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Core/GaiaEdible.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Fauna/GaiaCreatureAIController.h"
#include "Flora/GaiaFloraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/GaiaGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Core/GaiaDefaults.h"
#include "World/GaiaWorldGenerator.h"

namespace
{
	const FName ColorParam(TEXT("Color"));
}

AGaiaCreature::AGaiaCreature()
{
	PrimaryActorTick.bCanEverTick = true;

	// IA par defaut : tout PNJ pose ou spawne est possede par le controleur Gaia.
	AIControllerClass = AGaiaCreatureAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->InitCapsuleSize(45.f, 55.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // cliquable

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = BaseSpeed;
	Move->SetWalkableFloorAngle(55.f);
	Move->bUseRVOAvoidance = false;
	Move->MaxStepHeight = 60.f;

	GetMesh()->SetVisibility(false); // pas de squelette : rig de formes simples

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ShapeMaterial = MaterialFinder.Object;
	UStaticMesh* Sphere = SphereFinder.Object;
	UStaticMesh* Cylinder = CylinderFinder.Object;

	// --- Rig commun : toutes les especes partagent ces emplacements ---
	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(GetCapsuleComponent());

	BodyMesh = CreateShape(TEXT("Body"), Sphere, VisualRoot, FVector(0, 0, 0), FVector(1.1f, 0.8f, 0.7f));
	HeadMesh = CreateShape(TEXT("Head"), Sphere, VisualRoot, FVector(58, 0, 18), FVector(0.5f));
	EyeLeft = CreateShape(TEXT("EyeL"), Sphere, HeadMesh, FVector(40, 20, 20), FVector(0.22f));
	EyeRight = CreateShape(TEXT("EyeR"), Sphere, HeadMesh, FVector(40, -20, 20), FVector(0.22f));

	const FVector LegPositions[4] = { FVector(28, 24, -38), FVector(28, -24, -38), FVector(-28, 24, -38), FVector(-28, -24, -38) };
	for (int32 i = 0; i < 4; ++i)
	{
		LegMeshes.Add(CreateShape(*FString::Printf(TEXT("Leg%d"), i), Cylinder, VisualRoot, LegPositions[i], FVector(0.14f, 0.14f, 0.35f)));
	}

	DietRing = CreateShape(TEXT("DietRing"), Cylinder, GetCapsuleComponent(), FVector(0, 0, -54), FVector(1.2f, 1.2f, 0.01f));
	DietRing->SetCastShadow(false);

	auto MakeSlot = [this](const TCHAR* Name, const FVector& Location)
	{
		USceneComponent* Slot = CreateDefaultSubobject<USceneComponent>(Name);
		Slot->SetupAttachment(VisualRoot);
		Slot->SetRelativeLocation(Location);
		return Slot;
	};
	SlotHead = MakeSlot(TEXT("Slot_Head"), FVector(60, 0, 18));
	SlotBack = MakeSlot(TEXT("Slot_Back"), FVector(0, 0, 32));
	SlotTail = MakeSlot(TEXT("Slot_Tail"), FVector(-55, 0, 5));
	SlotLegs = MakeSlot(TEXT("Slot_Legs"), FVector(0, 0, -30));
	SlotBody = MakeSlot(TEXT("Slot_Body"), FVector(0, 0, 0));
}

void AGaiaCreature::ApplyProjectAssets()
{
	// Le rig garde ses emplacements ; seules les formes sont remplacees par le kit modulaire s'il existe.
	auto Swap = [](UStaticMeshComponent* Comp, const TCHAR* KitName)
	{
		if (Comp)
		{
			if (UStaticMesh* KitMesh = UGaiaDefaults::LoadIfExists<UStaticMesh>(UGaiaDefaults::KitMeshPath(KitName)))
			{
				Comp->SetStaticMesh(KitMesh);
			}
		}
	};
	Swap(BodyMesh, TEXT("Body"));
	Swap(HeadMesh, TEXT("Head"));
	Swap(EyeLeft, TEXT("Eye"));
	Swap(EyeRight, TEXT("Eye"));
	for (UStaticMeshComponent* Leg : LegMeshes) { Swap(Leg, TEXT("Leg")); }

	if (!ShapeMaterial || ShapeMaterial->GetPathName().StartsWith(TEXT("/Engine/")))
	{
		if (UMaterialInterface* ProjectMaterial = UGaiaDefaults::LoadIfExists<UMaterialInterface>(UGaiaDefaults::CreatureMaterialPath))
		{
			ShapeMaterial = ProjectMaterial;
		}
	}
}

UStaticMeshComponent* AGaiaCreature::CreateShape(const FName& Name, UStaticMesh* ShapeMesh, USceneComponent* Parent, const FVector& Location, const FVector& Scale)
{
	UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Comp->SetupAttachment(Parent);
	Comp->SetStaticMesh(ShapeMesh);
	Comp->SetRelativeLocation(Location);
	Comp->SetRelativeScale3D(Scale);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	return Comp;
}

// ------------------------------------------------------------------------------------------------
// Cycle de vie
// ------------------------------------------------------------------------------------------------

void AGaiaCreature::BeginPlay()
{
	Super::BeginPlay();

	if (!Genome.HasValidBrain())
	{
		FRandomStream Rng(FMath::Rand());
		const int32 KeptGeneration = Genome.Generation;
		Genome = GaiaGenetics::MakeRandom(Rng);
		Genome.Generation = KeptGeneration;
	}

	ApplyProjectAssets();

	if (ShapeMaterial)
	{
		BodyMaterial = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		RingMaterial = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		BodyMesh->SetMaterial(0, BodyMaterial);
		HeadMesh->SetMaterial(0, BodyMaterial);
		for (UStaticMeshComponent* Leg : LegMeshes) { Leg->SetMaterial(0, BodyMaterial); }
		DietRing->SetMaterial(0, RingMaterial);

		UMaterialInstanceDynamic* EyeMaterial = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		EyeMaterial->SetVectorParameterValue(ColorParam, FLinearColor(0.02f, 0.02f, 0.02f));
		EyeLeft->SetMaterial(0, EyeMaterial);
		EyeRight->SetMaterial(0, EyeMaterial);
	}

	RecomputeStats(true);
	Energy = MaxEnergy * 0.8f;
	LastLocation = GetActorLocation();

	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->RegisterCreature(this);
	}
}

void AGaiaCreature::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->UnregisterCreature(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AGaiaCreature::InitializeCreature(FName InSpeciesId, EGaiaDiet InDiet, const FGaiaGenome& InGenome, FLinearColor InColor, int32 StartLevel)
{
	SpeciesId = InSpeciesId;
	Diet = InDiet;
	Genome = InGenome;
	BaseColor = InColor;
	Level = FMath::Max(1, StartLevel);
	XPToNextLevel = 40.f * FMath::Pow(1.5f, static_cast<float>(Level - 1));
	if (HasActorBegunPlay())
	{
		RecomputeStats(true);
	}
}

void AGaiaCreature::RecomputeStats(bool bRefill)
{
	const float HealthRatio = GetHealthRatio();

	MaxHealth = BaseMaxHealth * Genome.Size + (Level - 1) * 12.f;
	Damage = BaseDamage * Genome.Size * (0.7f + 0.6f * Genome.Aggression) + (Level - 1) * 2.f;
	MoveSpeed = BaseSpeed * Genome.Speed / FMath::Sqrt(Genome.Size);
	Armor = 0.f;
	Regen = 0.5f;
	MaxEnergy = 100.f * Genome.Size;
	Abilities.Reset();

	for (const FGaiaMutation& M : Mutations)
	{
		MaxHealth += M.BonusMaxHealth;
		Damage += M.BonusDamage;
		MoveSpeed += M.BonusSpeed;
		Armor += M.BonusArmor;
		Regen += M.BonusRegen;
		if (M.Ability != EGaiaAbility::None)
		{
			Abilities.AddUnique(M.Ability);
		}
	}
	Armor = FMath::Clamp(Armor, 0.f, 0.7f);
	MoveSpeed = FMath::Max(150.f, MoveSpeed);
	Health = bRefill ? MaxHealth : FMath::Clamp(HealthRatio * MaxHealth, 1.f, MaxHealth);
	Energy = FMath::Min(Energy, MaxEnergy);
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;

	// Lisibilite : la taille visible traduit la taille genetique et le niveau.
	const float LevelScale = FMath::Min(1.f + 0.05f * (Level - 1), 1.5f);
	SetActorScale3D(FVector(Genome.Size * LevelScale));

	RefreshColors();
	OnHealthChanged.Broadcast(this, Health, MaxHealth);
}

FLinearColor AGaiaCreature::GetRingColor() const
{
	switch (Diet)
	{
	case EGaiaDiet::Herbivore: return FLinearColor(0.1f, 0.9f, 0.2f);
	case EGaiaDiet::Carnivore: return FLinearColor(1.f, 0.08f, 0.05f);
	default:				   return FLinearColor(1.f, 0.55f, 0.05f);
	}
}

void AGaiaCreature::RefreshColors()
{
	if (BodyMaterial)
	{
		// Les individus agressifs tirent vers le rouge : l'humeur se lit sur la peau.
		const FLinearColor Tint = FMath::Lerp(BaseColor, FLinearColor(0.6f, 0.1f, 0.05f), Genome.Aggression * 0.35f);
		BodyMaterial->SetVectorParameterValue(ColorParam, Tint);
	}
	if (RingMaterial)
	{
		RingMaterial->SetVectorParameterValue(ColorParam, GetRingColor());
	}
}

void AGaiaCreature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDead)
	{
		// Animation de mort : la carcasse s'enfonce et retrecit.
		DeathTime += DeltaSeconds;
		VisualRoot->SetRelativeScale3D(FVector(FMath::Max(0.05f, 1.f - DeathTime / 2.5f)));
		VisualRoot->SetRelativeRotation(FRotator(0.f, 0.f, FMath::Min(90.f, DeathTime * 120.f)));
		return;
	}

	TickMetabolism(DeltaSeconds);
	if (!bDead)
	{
		TickCommand(DeltaSeconds);
	}

	// Petite animation d'attaque : le corps se projette vers l'avant.
	if (AttackAnimTime > 0.f)
	{
		AttackAnimTime = FMath::Max(0.f, AttackAnimTime - DeltaSeconds);
		const float Lunge = FMath::Sin((1.f - AttackAnimTime / 0.3f) * PI) * 25.f;
		VisualRoot->SetRelativeLocation(FVector(Lunge, 0.f, 0.f));
	}
}

void AGaiaCreature::TickMetabolism(float DeltaSeconds)
{
	TimeAlive += DeltaSeconds;
	const FVector Location = GetActorLocation();
	const float Moved = FVector::Dist2D(Location, LastLocation);
	DistanceTravelled += Moved;
	LastLocation = Location;

	// Metabolisme : plus gros et plus rapide = plus gourmand.
	const bool bMoving = GetVelocity().SizeSquared2D() > 100.f;
	const float SprintFactor = GetCharacterMovement()->MaxWalkSpeed > MoveSpeed * 1.05f ? 1.6f : 1.f; // courir coute cher
	const float Drain = BaseEnergyDrain * (0.5f + 0.5f * Genome.Size) * (bMoving ? (0.6f + 0.4f * Genome.Speed) * SprintFactor : 0.5f);
	Energy -= Drain * DeltaSeconds;

	// Symbiose photosynthetique (Margulis) : au repos sur un sol vivant, la creature produit de l'energie.
	if (!bMoving && HasAbility(EGaiaAbility::Photosynthesis))
	{
		if (const AGaiaFloraManager* Flora = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>()->GetFloraManager())
		{
			Energy += 2.f * FMath::Min(1.f, Flora->GetBiomassAt(Location)) * DeltaSeconds;
		}
	}
	Energy = FMath::Clamp(Energy, 0.f, MaxEnergy);

	if (Energy > 0.f)
	{
		Health = FMath::Min(MaxHealth, Health + Regen * DeltaSeconds);
	}
	else
	{
		Health -= StarvationDamage * DeltaSeconds; // famine
		OnHealthChanged.Broadcast(this, Health, MaxHealth);
		if (Health <= 0.f)
		{
			Die(nullptr);
			return;
		}
	}

	// Venin : degats par seconde.
	if (VenomTimeLeft > 0.f)
	{
		VenomTimeLeft -= DeltaSeconds;
		VenomTickAccumulator += DeltaSeconds;
		if (VenomTickAccumulator >= 1.f)
		{
			VenomTickAccumulator -= 1.f;
			AController* Source = VenomSource.Get();
			UGameplayStatics::ApplyDamage(this, VenomDPS, Source, Source ? Source->GetPawn() : nullptr, UGaiaVenomDamageType::StaticClass());
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Ordres
// ------------------------------------------------------------------------------------------------

void AGaiaCreature::CommandMoveTo(const FVector& Location)
{
	Command = EGaiaCommand::MoveTo;
	MoveGoal = Location;
	CommandTarget.Reset();
}

void AGaiaCreature::CommandInteract(AActor* Target)
{
	if (!Target || Target == this)
	{
		return;
	}
	Command = EGaiaCommand::Interact;
	CommandTarget = Target;
}

void AGaiaCreature::CommandSteer(const FVector& Direction, float SpeedScale)
{
	Command = EGaiaCommand::Steer;
	SteerDirection = Direction.GetSafeNormal2D();
	SteerSpeedScale = SpeedScale;
	CommandTarget.Reset();
}

void AGaiaCreature::CommandGraze()
{
	Command = EGaiaCommand::Graze;
	CommandTarget.Reset();
}

void AGaiaCreature::StopCommand()
{
	Command = EGaiaCommand::None;
	CommandTarget.Reset();
}

float AGaiaCreature::GetReach(const AActor* Other) const
{
	if (!Other) { return AttackRange; }
	return AttackRange + GetSimpleCollisionRadius() + Other->GetSimpleCollisionRadius();
}

bool AGaiaCreature::IsBlockedByWater(const FVector& Direction) const
{
	if (HasAbility(EGaiaAbility::Swim))
	{
		return false;
	}
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	const AGaiaWorldGenerator* Gen = Eco ? Eco->GetWorldGenerator() : nullptr;
	if (!Gen || !Gen->IsGenerated())
	{
		return false;
	}
	const FVector Ahead = GetActorLocation() + Direction * (GetSimpleCollisionRadius() + 60.f);
	return Gen->IsWaterAt(Ahead) || !Gen->IsInsideWorld(Ahead, 200.f);
}

void AGaiaCreature::FaceTowards(const FVector& Location)
{
	const FVector Dir = (Location - GetActorLocation()).GetSafeNormal2D();
	if (!Dir.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Dir.Rotation(), GetWorld()->GetDeltaSeconds(), 10.f));
	}
}

void AGaiaCreature::TickCommand(float DeltaSeconds)
{
	FVector Desired = FVector::ZeroVector;
	float SpeedScale = 1.f;
	const FVector Location = GetActorLocation();

	switch (Command)
	{
	case EGaiaCommand::MoveTo:
	{
		const FVector ToGoal = (MoveGoal - Location) * FVector(1, 1, 0);
		if (ToGoal.Size() < 80.f)
		{
			Command = EGaiaCommand::None;
		}
		else
		{
			Desired = ToGoal.GetSafeNormal();
		}
		break;
	}
	case EGaiaCommand::Interact:
	{
		AActor* Target = CommandTarget.Get();
		if (!Target)
		{
			Command = EGaiaCommand::None;
			break;
		}
		const float Dist = FVector::Dist2D(Location, Target->GetActorLocation());
		const bool bInReach = Dist <= GetReach(Target);
		if (AGaiaCreature* Other = Cast<AGaiaCreature>(Target))
		{
			if (Other->IsDead())
			{
				Command = EGaiaCommand::None;
				break;
			}
			if (bInReach)
			{
				FaceTowards(Other->GetActorLocation());
				TryAttack(Other);
			}
			else
			{
				Desired = (Other->GetActorLocation() - Location).GetSafeNormal2D();
				SpeedScale = 1.25f; // charge : le predateur accelere pour rattraper sa proie
			}
		}
		else if (Target->Implements<UGaiaEdible>())
		{
			if (!CanEatPlants() || !IGaiaEdible::Execute_IsEdible(Target))
			{
				Command = EGaiaCommand::None;
				break;
			}
			if (bInReach)
			{
				FaceTowards(Target->GetActorLocation());
				TryEat(Target);
			}
			else
			{
				Desired = (Target->GetActorLocation() - Location).GetSafeNormal2D();
			}
		}
		else
		{
			Command = EGaiaCommand::None;
		}
		break;
	}
	case EGaiaCommand::Steer:
		Desired = SteerDirection;
		SpeedScale = SteerSpeedScale;
		break;
	case EGaiaCommand::Graze:
		if (!TryGraze() && GetWorld()->GetTimeSeconds() - LastEatTime > EatInterval * 3.f)
		{
			Command = EGaiaCommand::None; // plus rien a brouter
		}
		break;
	default:
		break;
	}

	if (HasAbility(EGaiaAbility::Sprint) && SpeedScale > 1.f)
	{
		SpeedScale *= 1.15f;
	}
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed * SpeedScale;

	if (!Desired.IsNearlyZero())
	{
		if (IsBlockedByWater(Desired))
		{
			if (Command == EGaiaCommand::MoveTo)
			{
				Command = EGaiaCommand::None; // le joueur s'arrete au rivage
			}
			return;
		}
		AddMovementInput(Desired, 1.f);
	}
}

// ------------------------------------------------------------------------------------------------
// Actions
// ------------------------------------------------------------------------------------------------

bool AGaiaCreature::TryAttack(AGaiaCreature* Target)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || !Target || Target->IsDead() || Now - LastAttackTime < AttackCooldown)
	{
		return false;
	}
	if (FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > GetReach(Target))
	{
		return false;
	}
	LastAttackTime = Now;
	AttackAnimTime = 0.3f;

	UGameplayStatics::ApplyDamage(Target, Damage, GetController(), this, UDamageType::StaticClass());
	if (HasAbility(EGaiaAbility::Venom))
	{
		Target->ApplyVenom(Damage * 0.3f, 5.f, GetController());
	}
	OnAttackPerformed(Target);
	return true;
}

bool AGaiaCreature::TryEat(AActor* Food)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || !Food || !CanEatPlants() || !Food->Implements<UGaiaEdible>() || Now - LastEatTime < EatInterval)
	{
		return false;
	}
	LastEatTime = Now;
	const float Amount = IGaiaEdible::Execute_Consume(Food, this, BiteSize);
	if (Amount > 0.f)
	{
		AddFood(Amount);
		AttackAnimTime = 0.3f;
		return true;
	}
	return false;
}

bool AGaiaCreature::TryGraze()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || !CanEatPlants() || Now - LastEatTime < EatInterval)
	{
		return false;
	}
	AGaiaFloraManager* Flora = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>()->GetFloraManager();
	if (!Flora)
	{
		return false;
	}
	const float Taken = Flora->ConsumeBiomass(GetActorLocation(), 0.35f);
	if (Taken <= 0.01f)
	{
		return false;
	}
	LastEatTime = Now;
	AddFood(Taken * BiomassFoodValue);
	// Boucle gaienne : les dejections fertilisent le sol broute.
	Flora->Fertilize(GetActorLocation() - GetActorForwardVector() * 300.f, 0.05f);
	return true;
}

void AGaiaCreature::AddFood(float Amount)
{
	if (Amount <= 0.f) { return; }
	Energy = FMath::Min(MaxEnergy, Energy + Amount);
	FoodEaten += Amount;
	GainXP(Amount * XPPerFood);
	OnFoodEaten(Amount);
}

void AGaiaCreature::GainXP(float Amount)
{
	if (bDead || Amount <= 0.f) { return; }
	XP += Amount * XPMultiplier;
	while (XP >= XPToNextLevel)
	{
		XP -= XPToNextLevel;
		++Level;
		XPToNextLevel *= 1.5f;
		RecomputeStats(false);
		Health = FMath::Min(MaxHealth, Health + MaxHealth * 0.25f); // petit soin a la montee de niveau
		OnLevelUp.Broadcast(this, Level);
		HandleLevelUp();
	}
}

void AGaiaCreature::HandleLevelUp_Implementation()
{
	// PNJ : evolution automatique (une mutation tiree au hasard, ponderee par son vecu).
	const TArray<FGaiaMutation> Choices = RollMutationChoices(1);
	if (Choices.Num() > 0)
	{
		ApplyMutation(Choices[0]);
		if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
		{
			// Une ligne par espece toutes les 20 s : le journal reste lisible quand un troupeau entier evolue.
			Eco->PushEventThrottled(FString::Printf(TEXT("%s Nv%d mute : %s"), *SpeciesId.ToString(), Level, *Choices[0].DisplayName.ToString()),
				SpeciesId, 1, FName(*(SpeciesId.ToString() + TEXT(".mutation"))), 20.f);
		}
	}
}

void AGaiaCreature::ApplyVenom(float DamagePerSecond, float Duration, AController* VenomInstigator)
{
	VenomDPS = FMath::Max(VenomDPS, DamagePerSecond);
	VenomTimeLeft = FMath::Max(VenomTimeLeft, Duration);
	VenomSource = VenomInstigator;
}

float AGaiaCreature::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead)
	{
		return 0.f;
	}
	const float Raw = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	const float Actual = Raw * (1.f - Armor);
	if (Actual <= 0.f)
	{
		return 0.f;
	}

	Health -= Actual;
	DamageTaken += Actual;

	AGaiaCreature* Attacker = Cast<AGaiaCreature>(DamageCauser);
	if (!Attacker && EventInstigator)
	{
		Attacker = Cast<AGaiaCreature>(EventInstigator->GetPawn());
	}
	if (Attacker && Attacker != this)
	{
		LastAttacker = Attacker;
		LastAttackedTime = GetWorld()->GetTimeSeconds();

		// Epines : renvoi d'une partie des degats de melee.
		const bool bIsMelee = DamageEvent.DamageTypeClass == nullptr || DamageEvent.DamageTypeClass == UDamageType::StaticClass();
		if (bIsMelee && HasAbility(EGaiaAbility::Spikes))
		{
			UGameplayStatics::ApplyDamage(Attacker, Actual * 0.3f, GetController(), this, UGaiaThornsDamageType::StaticClass());
		}
	}

	OnHealthChanged.Broadcast(this, Health, MaxHealth);
	if (Health <= 0.f)
	{
		Die(Attacker ? static_cast<AActor*>(Attacker) : DamageCauser);
	}
	return Actual;
}

void AGaiaCreature::Die(AActor* Killer)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	Health = 0.f;
	BehaviorState = EGaiaBehaviorState::Idle;
	StopCommand();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Recompense du tueur : XP + nourriture pour les predateurs.
	if (AGaiaCreature* KillerCreature = Cast<AGaiaCreature>(Killer))
	{
		if (!KillerCreature->IsDead())
		{
			KillerCreature->Kills++;
			if (KillerCreature->CanHunt())
			{
				KillerCreature->AddFood(MaxHealth * 0.6f);
			}
			KillerCreature->GainXP(Level * XPPerVictimLevel);
		}
	}

	// La carcasse nourrit le sol (boucle de recyclage).
	if (AGaiaFloraManager* Flora = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>()->GetFloraManager())
	{
		Flora->Fertilize(GetActorLocation(), 0.6f);
	}

	OnCreatureDied.Broadcast(this, Killer);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AGaiaGameMode* GM = GetWorld()->GetAuthGameMode<AGaiaGameMode>())
		{
			GM->NotifyPlayerCreatureDied(PC);
		}
	}
	else if (AController* C = GetController())
	{
		C->UnPossess();
		C->Destroy();
	}
	SetLifeSpan(3.f);
}

float AGaiaCreature::GetTimeSinceAttacked() const
{
	return GetWorld()->GetTimeSeconds() - LastAttackedTime;
}

float AGaiaCreature::GetPowerRating() const
{
	return (MaxHealth / 100.f) * (Damage / 10.f) * (1.f + Armor) * (0.5f + 0.5f * GetHealthRatio());
}

float AGaiaCreature::GetFitness() const
{
	return TimeAlive * 0.1f + FoodEaten * 0.05f + Kills * 8.f + Offspring * 15.f + (Level - 1) * 3.f;
}

// ------------------------------------------------------------------------------------------------
// Mutations (systeme modulaire)
// ------------------------------------------------------------------------------------------------

USceneComponent* AGaiaCreature::GetSlotComponent(EGaiaMutationSlot Slot) const
{
	switch (Slot)
	{
	case EGaiaMutationSlot::Head: return SlotHead;
	case EGaiaMutationSlot::Back: return SlotBack;
	case EGaiaMutationSlot::Tail: return SlotTail;
	case EGaiaMutationSlot::Legs: return SlotLegs;
	default:					  return SlotBody;
	}
}

void AGaiaCreature::ApplyMutation(const FGaiaMutation& Mutation)
{
	if (!Mutation.IsValid())
	{
		return;
	}

	// Un seul morceau par emplacement : la nouvelle mutation remplace l'ancienne.
	const FName SlotTag(*StaticEnum<EGaiaMutationSlot>()->GetNameStringByValue(static_cast<int64>(Mutation.Slot)));
	Mutations.RemoveAll([&Mutation](const FGaiaMutation& M) { return M.Slot == Mutation.Slot; });
	for (int32 i = MutationMeshes.Num() - 1; i >= 0; --i)
	{
		UStaticMeshComponent* Comp = MutationMeshes[i];
		if (!Comp || Comp->ComponentHasTag(SlotTag))
		{
			if (Comp) { Comp->DestroyComponent(); }
			MutationMeshes.RemoveAt(i);
		}
	}
	Mutations.Add(Mutation);

	// Greffe des morceaux de mesh sur le rig commun.
	USceneComponent* SlotComp = GetSlotComponent(Mutation.Slot);
	UMaterialInstanceDynamic* PartMaterial = ShapeMaterial ? UMaterialInstanceDynamic::Create(ShapeMaterial, this) : nullptr;
	if (PartMaterial)
	{
		PartMaterial->SetVectorParameterValue(ColorParam, Mutation.Color);
	}
	for (const FGaiaMutationPart& Part : Mutation.Parts)
	{
		// Mesh du kit s'il a ete importe, sinon forme du moteur de meme encombrement.
		UStaticMesh* PartMesh = Part.Mesh.IsNull() ? nullptr : UGaiaDefaults::LoadIfExists<UStaticMesh>(Part.Mesh.ToSoftObjectPath().ToString());
		if (!PartMesh)
		{
			PartMesh = Part.FallbackMesh.LoadSynchronous();
		}
		if (!PartMesh)
		{
			continue;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(PartMesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->ComponentTags.Add(SlotTag);
		Comp->RegisterComponent();
		Comp->AttachToComponent(SlotComp, FAttachmentTransformRules::KeepRelativeTransform);
		Comp->SetRelativeTransform(FTransform(Part.Rotation, Part.Offset, Part.Scale));
		if (PartMaterial)
		{
			Comp->SetMaterial(0, PartMaterial);
		}
		MutationMeshes.Add(Comp);
	}

	RecomputeStats(false);
	OnMutationApplied.Broadcast(this, Mutation);
}

TArray<FGaiaMutation> AGaiaCreature::RollMutationChoices(int32 Count) const
{
	TArray<FGaiaMutation> Result;
	const UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>();
	if (!Eco)
	{
		return Result;
	}

	TArray<FGaiaMutation> Pool = Eco->GetMutationPool();
	Pool.RemoveAll([this](const FGaiaMutation& M)
	{
		return M.MinLevel > Level || Mutations.ContainsByPredicate([&M](const FGaiaMutation& Owned) { return Owned.Id == M.Id; });
	});

	// Poids par famille selon le vecu de la creature.
	auto StyleWeight = [this](EGaiaMutationStyle Style)
	{
		switch (Style)
		{
		case EGaiaMutationStyle::Offensive: return 1.f + Kills * 0.6f + (CanHunt() ? 0.5f : 0.f);
		case EGaiaMutationStyle::Defensive: return 1.f + DamageTaken / 80.f;
		case EGaiaMutationStyle::Mobility:	return 1.f + DistanceTravelled / 40000.f;
		default:							return 1.f + FoodEaten / 150.f;
		}
	};

	FRandomStream Rng(FMath::Rand());
	while (Result.Num() < Count && Pool.Num() > 0)
	{
		float Total = 0.f;
		for (const FGaiaMutation& M : Pool) { Total += StyleWeight(M.Style); }
		float Pick = Rng.FRand() * Total;
		int32 Chosen = Pool.Num() - 1;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			Pick -= StyleWeight(Pool[i].Style);
			if (Pick <= 0.f) { Chosen = i; break; }
		}
		Result.Add(Pool[Chosen]);
		Pool.RemoveAtSwap(Chosen);
	}
	return Result;
}
