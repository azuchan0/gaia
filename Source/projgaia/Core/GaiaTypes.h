#pragma once

#include "CoreMinimal.h"
#include "GaiaTypes.generated.h"

class UStaticMesh;

UENUM(BlueprintType)
enum class EGaiaBiome : uint8
{
	DeepWater	UMETA(DisplayName = "Deep ocean"),
	Reef		UMETA(DisplayName = "Reef"),
	Beach		UMETA(DisplayName = "Beach"),
	Desert		UMETA(DisplayName = "Desert"),
	Grassland	UMETA(DisplayName = "Grassland"),
	Forest		UMETA(DisplayName = "Forest"),
	Swamp		UMETA(DisplayName = "Swamp"),
	Mountain	UMETA(DisplayName = "Mountain"),
	Snow		UMETA(DisplayName = "Snow"),
	Count		UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EGaiaWorldPreset : uint8
{
	Custom		UMETA(DisplayName = "Custom (manual parameters)"),
	Archipelago	UMETA(DisplayName = "Humid Archipelago"),
	Pangaea		UMETA(DisplayName = "Temperate Pangaea"),
	AridHighlands UMETA(DisplayName = "Arid Highlands"),
	Wetlands	UMETA(DisplayName = "Primordial Wetlands")
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaWorldParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|World")
	int32 Seed = 1337;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|World", meta = (ClampMin = 32, ClampMax = 256))
	int32 Resolution = 128;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|World", meta = (ClampMin = 100, ClampMax = 2000))
	float CellSize = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Fractal Noise", meta = (ClampMin = 0.5, ClampMax = 10))
	float NoiseScale = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Fractal Noise", meta = (ClampMin = 0.1, ClampMax = 0.9))
	float Roughness = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Fractal Noise", meta = (ClampMin = 1, ClampMax = 10))
	int32 Octaves = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Fractal Noise", meta = (ClampMin = 1.5, ClampMax = 3.5))
	float Lacunarity = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Fractal Noise", meta = (ClampMin = 0, ClampMax = 1.5))
	float DomainWarp = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Terrain", meta = (ClampMin = 500, ClampMax = 20000))
	float AltitudeScale = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Terrain", meta = (ClampMin = 0, ClampMax = 0.8))
	float SeaLevel = 0.38f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Terrain", meta = (ClampMin = 0, ClampMax = 1))
	float IslandFalloff = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Climate", meta = (ClampMin = 0, ClampMax = 1))
	float Humidity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|WFC", meta = (ClampMin = 8, ClampMax = 96))
	int32 BiomeGridResolution = 48;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|WFC", meta = (ClampMin = 1, ClampMax = 50))
	int32 WFCMaxAttempts = 10;
};

namespace GaiaBiome
{
	PROJGAIA_API FLinearColor GetColor(EGaiaBiome Biome);
	PROJGAIA_API bool IsWater(EGaiaBiome Biome);
	PROJGAIA_API FString GetName(EGaiaBiome Biome);
	PROJGAIA_API FString GetPresetName(EGaiaWorldPreset Preset);
}

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaLSystemRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	FString Predecessor = TEXT("F");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	FString Successor = TEXT("F");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0))
	float Probability = 1.f;
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaPlantSpecies
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Species")
	FName Name = TEXT("Plant");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	FString Axiom = TEXT("F");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	TArray<FGaiaLSystemRule> Rules;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0, ClampMax = 7))
	int32 Iterations = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0, ClampMax = 180))
	float BranchAngle = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0, ClampMax = 45))
	float AngleJitter = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 1))
	float SegmentLength = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0.3, ClampMax = 1.2))
	float LengthDecay = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0.5))
	float BaseRadius = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0.2, ClampMax = 1))
	float RadiusDecay = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = -1, ClampMax = 1))
	float Tropism = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0))
	float LeafSize = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering")
	FLinearColor TrunkColor = FLinearColor(0.25f, 0.15f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendering")
	FLinearColor LeafColor = FLinearColor(0.1f, 0.55f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecology", meta = (ClampMin = 1))
	float Nutrition = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecology", meta = (ClampMin = 0))
	float GrowthRate = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecology")
	TArray<EGaiaBiome> PreferredBiomes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecology", meta = (ClampMin = 0))
	int32 InitialCount = 25;
};

UENUM(BlueprintType)
enum class EGaiaDiet : uint8
{
	Herbivore	UMETA(DisplayName = "Herbivore"),
	Carnivore	UMETA(DisplayName = "Carnivore"),
	Omnivore	UMETA(DisplayName = "Omnivore")
};

UENUM(BlueprintType)
enum class EGaiaBehaviorState : uint8
{
	Idle		UMETA(DisplayName = "Idle"),
	Wander		UMETA(DisplayName = "Wander / Herd"),
	SeekFood	UMETA(DisplayName = "Seek food"),
	Eat			UMETA(DisplayName = "Eat"),
	Hunt		UMETA(DisplayName = "Hunt"),
	Flee		UMETA(DisplayName = "Flee"),
	Player		UMETA(DisplayName = "Player")
};

UENUM(BlueprintType)
enum class EGaiaMutationSlot : uint8
{
	Head, Back, Tail, Legs, Body
};

UENUM(BlueprintType)
enum class EGaiaAbility : uint8
{
	None,
	Spikes		UMETA(DisplayName = "Spikes (reflect damage)"),
	Venom		UMETA(DisplayName = "Venom (damage over time)"),
	Swim		UMETA(DisplayName = "Swim (can enter water)"),
	Photosynthesis UMETA(DisplayName = "Photosynthetic symbiosis (energy at rest)"),
	Camouflage	UMETA(DisplayName = "Camouflage (harder to detect)"),
	Sprint		UMETA(DisplayName = "Sprint")
};

UENUM(BlueprintType)
enum class EGaiaMutationStyle : uint8
{
	Offensive, Defensive, Mobility, Symbiosis
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaMutationPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	TSoftObjectPtr<UStaticMesh> FallbackMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FVector Scale = FVector(0.3f);
};

USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaMutation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FName Id = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	EGaiaMutationSlot Slot = EGaiaMutationSlot::Back;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	EGaiaMutationStyle Style = EGaiaMutationStyle::Offensive;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	EGaiaAbility Ability = EGaiaAbility::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation", meta = (ClampMin = 1))
	int32 MinLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	TArray<FGaiaMutationPart> Parts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusMaxHealth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusSpeed = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusArmor = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusRegen = 0.f;

	bool IsValid() const { return !Id.IsNone(); }
};
