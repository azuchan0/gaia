// Projet GAIA - Partie 1 : generateur de monde (bruit fractal + Wave Function Collapse).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "ProceduralMeshComponent.h"
#include "GaiaWorldGenerator.generated.h"

class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGaiaOnWorldGenerated, AGaiaWorldGenerator*, Generator);

/**
 * Genere le terrain de l'ecosysteme :
 *  1. Heightmap par bruit de Perlin fractal (fBm) + distorsion de domaine + effet ile.
 *  2. Carte d'humidite par un second bruit, biaisee par le parametre Humidity.
 *  3. Grille de biomes resolue par Wave Function Collapse, guidee par altitude et humidite.
 *  4. Mesh procedural colore par biome (avec collision) + export PNG/CSV pour les autres parties.
 *
 * Utilisation sans code : poser l'acteur, choisir un Preset (ou "Personnalise"), changer Seed, cliquer "Generate".
 */
UCLASS(Blueprintable, meta = (DisplayName = "Gaia World Generator"))
class PROJGAIA_API AGaiaWorldGenerator : public AActor
{
	GENERATED_BODY()

public:
	AGaiaWorldGenerator();

	/** Configuration pre-reglee. "Personnalise" = utilise Params tel quel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Monde")
	EGaiaWorldPreset Preset = EGaiaWorldPreset::Archipelago;

	/** Tous les parametres du generateur (voir les infobulles de chaque champ). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Monde")
	FGaiaWorldParams Params;

	/** Regenere automatiquement dans l'editeur quand un parametre change. */
	UPROPERTY(EditAnywhere, Category = "Gaia|Monde")
	bool bGenerateInEditor = true;

	/** Exporte heightmap / masques / CSV dans Saved/Gaia a chaque generation en jeu. */
	UPROPERTY(EditAnywhere, Category = "Gaia|Export")
	bool bExportOnGenerate = true;

	/** Materiau du terrain : doit afficher la couleur de sommet (Vertex Color). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu")
	TObjectPtr<UMaterialInterface> TerrainMaterial;

	UPROPERTY(BlueprintAssignable, Category = "Gaia|Monde")
	FGaiaOnWorldGenerated OnWorldGenerated;

	// --- Commandes (boutons dans le panneau Details) ---

	/** Genere le monde avec les parametres actuels (le preset est applique s'il n'est pas "Personnalise"). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Monde")
	void Generate();

	/** Tire une nouvelle graine puis regenere. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Monde")
	void RandomizeSeedAndGenerate();

	/** Ecrit les cartes dans Saved/Gaia/<preset>_<seed>/. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Gaia|Export")
	void ExportMaps() const;

	UFUNCTION(BlueprintCallable, Category = "Gaia|Monde")
	void SetPresetAndSeed(EGaiaWorldPreset NewPreset, int32 NewSeed);

	/** Valeurs des parametres pour un preset donne (la graine est conservee). */
	static FGaiaWorldParams MakePresetParams(EGaiaWorldPreset InPreset, const FGaiaWorldParams& Base);

	// --- Requetes utilisees par la Flore (partie 2) et la Faune (partie 3) ---

	bool IsGenerated() const { return GeneratedResolution > 1; }
	int32 GetResolution() const { return GeneratedResolution; }

	/** Altitude du sol (Z monde) a une position. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	float GetGroundZ(const FVector& WorldLocation) const;

	/** Humidite [0,1] a une position. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	float GetMoistureAt(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	EGaiaBiome GetBiomeAt(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	bool IsWaterAt(const FVector& WorldLocation) const;

	/** Vrai si la position est dans les limites de la carte (avec une marge en cm). */
	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	bool IsInsideWorld(const FVector& WorldLocation, float Margin = 0.f) const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	FVector GetWorldCenter() const;

	/** Demi-taille du monde en cm. */
	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	float GetHalfSize() const;

	UFUNCTION(BlueprintPure, Category = "Gaia|Monde")
	float GetSeaLevelZ() const;

	/** Cherche un point au sol dont le biome fait partie de AllowedBiomes (vide = toute terre emergee). */
	bool FindRandomLocation(FRandomStream& Rng, const TArray<EGaiaBiome>& AllowedBiomes, FVector& OutLocation, int32 MaxTries = 200) const;

	/** Conversions grille <-> monde (grille = sommets du terrain). */
	FIntPoint WorldToGrid(const FVector& WorldLocation) const;
	FVector GridToWorld(int32 X, int32 Y) const;

	EGaiaBiome GetBiomeAtGrid(int32 X, int32 Y) const { return VertexBiomes[Index(X, Y)]; }
	float GetMoistureAtGrid(int32 X, int32 Y) const { return Moisture[Index(X, Y)]; }
	float GetHeight01AtGrid(int32 X, int32 Y) const { return FinalHeights01[Index(X, Y)]; }

	/**
	 * Melange une couleur par sommet (RGB + alpha = intensite) par-dessus la couleur des biomes.
	 * Utilise par l'automate cellulaire pour peindre la biomasse directement sur le terrain.
	 */
	void ApplyColorOverlay(const TArray<FLinearColor>& Overlay);

	/** Infos lisibles pour le HUD. */
	FString GetDescription() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rendu")
	TObjectPtr<UProceduralMeshComponent> TerrainMesh;

private:
	int32 Index(int32 X, int32 Y) const { return Y * GeneratedResolution + X; }

	void GenerateHeightAndMoisture(const FGaiaWorldParams& P);
	void SolveBiomes(const FGaiaWorldParams& P);
	void BuildMesh(const FGaiaWorldParams& P);

	/** Biome "ideal" selon altitude/humidite : sert d'a priori pour le WFC. */
	static EGaiaBiome ClassifyBiome(float Height01, float Moisture01, float SeaLevel);

	/** Echantillonnage bilineaire d'une grille de sommets. */
	float SampleBilinear(const TArray<float>& Grid, float GX, float GY) const;

	FGaiaWorldParams ActiveParams;
	int32 GeneratedResolution = 0;
	int32 WFCAttemptsUsed = 0;
	bool bWFCSucceeded = false;

	TArray<float> RawHeights01;		// sortie du bruit fractal normalisee
	TArray<float> FinalHeights01;	// apres aplanissement de l'eau
	TArray<float> Moisture;
	TArray<EGaiaBiome> BiomeGrid;	// grille WFC (BiomeGridResolution^2)
	TArray<EGaiaBiome> VertexBiomes;// biome de chaque sommet

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<FLinearColor> BaseColors;
	TArray<FLinearColor> DisplayColors;
};
