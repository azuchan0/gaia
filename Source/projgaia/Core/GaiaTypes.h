// Projet GAIA - Types partages entre les trois systemes (Monde, Flore, Faune).
#pragma once

#include "CoreMinimal.h"
#include "GaiaTypes.generated.h"

class UStaticMesh;

// ---------------------------------------------------------------------------------------------
// PARTIE 1 - MONDE
// ---------------------------------------------------------------------------------------------

/**
 * Biomes produits par le generateur de monde.
 * L'ordre compte : la valeur sert d'index de bit dans le solveur Wave Function Collapse.
 */
UENUM(BlueprintType)
enum class EGaiaBiome : uint8
{
	DeepWater	UMETA(DisplayName = "Ocean profond"),
	Reef		UMETA(DisplayName = "Recif"),
	Beach		UMETA(DisplayName = "Plage"),
	Desert		UMETA(DisplayName = "Desert"),
	Grassland	UMETA(DisplayName = "Prairie"),
	Forest		UMETA(DisplayName = "Foret"),
	Swamp		UMETA(DisplayName = "Marais"),
	Mountain	UMETA(DisplayName = "Montagne"),
	Snow		UMETA(DisplayName = "Neige"),
	Count		UMETA(Hidden)
};

/** Configurations de monde pre-reglees (au moins 3 configurations distinctes exigees). */
UENUM(BlueprintType)
enum class EGaiaWorldPreset : uint8
{
	Custom		UMETA(DisplayName = "Personnalise (parametres manuels)"),
	Archipelago	UMETA(DisplayName = "Archipel humide"),
	Pangaea		UMETA(DisplayName = "Pangee temperee"),
	AridHighlands UMETA(DisplayName = "Hautes terres arides"),
	Wetlands	UMETA(DisplayName = "Marecages primordiaux")
};

/**
 * Parametres du generateur de monde. Tous sont exposes dans l'editeur :
 * un tiers peut regenerer une variation du monde sans lire le code (meme Seed + memes parametres = meme monde).
 */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaWorldParams
{
	GENERATED_BODY()

	/** Graine aleatoire. Deux generations avec la meme graine et les memes parametres donnent exactement le meme monde. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Monde")
	int32 Seed = 1337;

	/** Nombre de sommets par cote du terrain (resolution de la heightmap exportee). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Monde", meta = (ClampMin = 32, ClampMax = 256))
	int32 Resolution = 128;

	/** Distance entre deux sommets, en cm. Taille du monde = (Resolution - 1) * CellSize. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Monde", meta = (ClampMin = 100, ClampMax = 2000))
	float CellSize = 400.f;

	/** ECHELLE du bruit : nombre de "continents" sur la largeur de la carte. Petit = grandes masses, grand = morcele. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Bruit fractal", meta = (ClampMin = 0.5, ClampMax = 10))
	float NoiseScale = 2.5f;

	/** RUGOSITE (persistance du fBm) : amplitude conservee d'une octave a la suivante. 0.3 = doux, 0.65 = tres accidente. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Bruit fractal", meta = (ClampMin = 0.1, ClampMax = 0.9))
	float Roughness = 0.5f;

	/** Nombre d'octaves du bruit fractal (niveaux de details superposes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Bruit fractal", meta = (ClampMin = 1, ClampMax = 10))
	int32 Octaves = 6;

	/** Lacunarite : multiplication de frequence entre deux octaves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Bruit fractal", meta = (ClampMin = 1.5, ClampMax = 3.5))
	float Lacunarity = 2.f;

	/** Distorsion de domaine : deforme les coordonnees du bruit pour des cotes plus organiques. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Bruit fractal", meta = (ClampMin = 0, ClampMax = 1.5))
	float DomainWarp = 0.35f;

	/** ALTITUDE maximale du relief, en cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Relief", meta = (ClampMin = 500, ClampMax = 20000))
	float AltitudeScale = 6000.f;

	/** Niveau de la mer (0..1) : proportion de l'altitude normalisee sous l'eau. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Relief", meta = (ClampMin = 0, ClampMax = 0.8))
	float SeaLevel = 0.38f;

	/** Effet "ile" : abaisse l'altitude vers les bords de la carte (0 = aucun, 1 = ile entouree d'ocean). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Relief", meta = (ClampMin = 0, ClampMax = 1))
	float IslandFalloff = 0.6f;

	/** TAUX D'HUMIDITE global (0 = aride, 1 = detrempe). Module les biomes ET les regles des automates de la partie 2. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Climat", meta = (ClampMin = 0, ClampMax = 1))
	float Humidity = 0.5f;

	/** Resolution de la grille de tuiles de biomes resolue par Wave Function Collapse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|WFC", meta = (ClampMin = 8, ClampMax = 96))
	int32 BiomeGridResolution = 48;

	/** Nombre d'essais du WFC en cas de contradiction avant de basculer sur la classification directe. */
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

// ---------------------------------------------------------------------------------------------
// PARTIE 2 - FLORE
// ---------------------------------------------------------------------------------------------

/** Regle de reecriture d'un L-system stochastique : Predecessor -> Successor avec une probabilite. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaLSystemRule
{
	GENERATED_BODY()

	/** Symbole remplace (un seul caractere). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	FString Predecessor = TEXT("F");

	/** Chaine de remplacement. Alphabet : F avance+trace, f avance, +/- lacet, &/^ tangage, \\ / roulis, | demi-tour, [ ] pile, L feuille/fleur. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	FString Successor = TEXT("F");

	/** Poids de la regle quand plusieurs regles partagent le meme predecesseur (L-system stochastique). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0))
	float Probability = 1.f;
};

/** Espece vegetale = un L-system parametrique + son ecologie (biomes, valeur nutritive, repousse). */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaPlantSpecies
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Espece")
	FName Name = TEXT("Plante");

	/** Mot de depart du L-system. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	FString Axiom = TEXT("F");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System")
	TArray<FGaiaLSystemRule> Rules;

	/** Nombre de reecritures. Attention : la taille de la chaine croit exponentiellement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0, ClampMax = 7))
	int32 Iterations = 4;

	/** ANGLE DE BRANCHEMENT en degres (rotations + - & ^ \\ /). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0, ClampMax = 180))
	float BranchAngle = 25.f;

	/** Variation aleatoire de l'angle (degres) : evite les plantes parfaitement symetriques. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0, ClampMax = 45))
	float AngleJitter = 6.f;

	/** Longueur d'un segment F a la base (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 1))
	float SegmentLength = 60.f;

	/** Facteur de longueur par niveau de branche (profondeur de pile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0.3, ClampMax = 1.2))
	float LengthDecay = 0.8f;

	/** Rayon du tronc (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0.5))
	float BaseRadius = 12.f;

	/** Facteur de rayon par niveau de branche. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0.2, ClampMax = 1))
	float RadiusDecay = 0.65f;

	/** Tropisme : courbure des segments vers le haut (>0, phototropisme) ou vers le bas (<0, gravitropisme). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = -1, ClampMax = 1))
	float Tropism = 0.1f;

	/** Taille des feuilles / fleurs (symbole L), en cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|L-System", meta = (ClampMin = 0))
	float LeafSize = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu")
	FLinearColor TrunkColor = FLinearColor(0.25f, 0.15f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu")
	FLinearColor LeafColor = FLinearColor(0.1f, 0.55f, 0.15f);

	/** Quantite de nourriture d'une plante adulte. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecologie", meta = (ClampMin = 1))
	float Nutrition = 40.f;

	/** TAUX DE CROISSANCE : fraction de croissance regagnee par seconde (multipliee par la biomasse locale). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecologie", meta = (ClampMin = 0))
	float GrowthRate = 0.02f;

	/** Biomes ou l'espece peut germer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecologie")
	TArray<EGaiaBiome> PreferredBiomes;

	/** Nombre de plantes de cette espece au demarrage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Ecologie", meta = (ClampMin = 0))
	int32 InitialCount = 25;
};

// ---------------------------------------------------------------------------------------------
// PARTIE 3 - FAUNE / GAMEPLAY
// ---------------------------------------------------------------------------------------------

UENUM(BlueprintType)
enum class EGaiaDiet : uint8
{
	Herbivore	UMETA(DisplayName = "Herbivore"),
	Carnivore	UMETA(DisplayName = "Carnivore"),
	Omnivore	UMETA(DisplayName = "Omnivore")
};

/** Etat comportemental courant d'une creature, affiche au-dessus d'elle pour la lisibilite. */
UENUM(BlueprintType)
enum class EGaiaBehaviorState : uint8
{
	Idle		UMETA(DisplayName = "Repos"),
	Wander		UMETA(DisplayName = "Errance / Troupeau"),
	SeekFood	UMETA(DisplayName = "Cherche nourriture"),
	Eat			UMETA(DisplayName = "Se nourrit"),
	Hunt		UMETA(DisplayName = "Chasse"),
	Flee		UMETA(DisplayName = "Fuite"),
	Player		UMETA(DisplayName = "Joueur")
};

/** Emplacement d'un morceau de mesh modulaire (rig commun a toutes les creatures). */
UENUM(BlueprintType)
enum class EGaiaMutationSlot : uint8
{
	Head, Back, Tail, Legs, Body
};

/** Capacites speciales debloquees par les mutations. */
UENUM(BlueprintType)
enum class EGaiaAbility : uint8
{
	None,
	Spikes		UMETA(DisplayName = "Epines (renvoie les degats)"),
	Venom		UMETA(DisplayName = "Venin (degats sur la duree)"),
	Swim		UMETA(DisplayName = "Nage (peut entrer dans l'eau)"),
	Photosynthesis UMETA(DisplayName = "Symbiose photosynthetique (energie au repos)"),
	Camouflage	UMETA(DisplayName = "Camouflage (moins detecte)"),
	Sprint		UMETA(DisplayName = "Sprint")
};

/** Famille d'une mutation : sert a biaiser le tirage "semi-aleatoire" selon le style de jeu. */
UENUM(BlueprintType)
enum class EGaiaMutationStyle : uint8
{
	Offensive, Defensive, Mobility, Symbiosis
};

/** Un morceau de mesh attache a un slot de la creature. */
USTRUCT(BlueprintType)
struct PROJGAIA_API FGaiaMutationPart
{
	GENERATED_BODY()

	/** Mesh du kit modulaire (Content/Gaia/Meshes/Creatures). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Forme du moteur utilisee si le mesh du kit n'existe pas (projet sans assets). Meme encombrement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	TSoftObjectPtr<UStaticMesh> FallbackMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FVector Scale = FVector(0.3f);
};

/** Amelioration debloquee a la montee de niveau. Visible sur la creature via des morceaux de mesh. */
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

	/** Niveau minimum pour pouvoir tirer cette mutation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation", meta = (ClampMin = 1))
	int32 MinLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	TArray<FGaiaMutationPart> Parts;

	/** Couleur des morceaux de mesh : chaque famille a sa couleur pour etre reconnue d'un coup d'oeil. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Mutation")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusMaxHealth = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusSpeed = 0.f;

	/** Reduction des degats (0..1, cumulee et plafonnee a 0.7). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusArmor = 0.f;

	/** PV regeneres par seconde. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Stats")
	float BonusRegen = 0.f;

	bool IsValid() const { return !Id.IsNone(); }
};
