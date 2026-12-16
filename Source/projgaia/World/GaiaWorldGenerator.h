// Projet GAIA - Partie 1 : generateur de monde (bruit fractal + Wave Function Collapse).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/GaiaTypes.h"
#include "ProceduralMeshComponent.h"
#include "World/GaiaNoise.h"
#include "GaiaWorldGenerator.generated.h"

class UMaterialInterface;
class UStaticMeshComponent;
class UTexture2D;
class UMaterialInstanceDynamic;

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

	/** Materiau de la surface de l'eau (M_GaiaWater par defaut). Sans lui, l'eau est peinte sur le terrain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu")
	TObjectPtr<UMaterialInterface> WaterMaterial;

	/**
	 * Subdivision du mesh affiche par rapport a la grille de simulation (2 = 4 fois plus de triangles).
	 * Le relief est lisse par interpolation bicubique : la simulation (flore, faune) garde sa grille.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu", meta = (ClampMin = "1", ClampMax = "4"))
	int32 RenderSubdivision = 2;

	/** Micro-relief ajoute aux terres (fraction de AltitudeScale) : casse l'aspect lisse du bruit basse frequence. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu", meta = (ClampMin = "0.0", ClampMax = "0.03"))
	float DetailAmplitude = 0.008f;

	/** Profondeur maximale des fonds marins sous la surface (fraction de AltitudeScale). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaia|Rendu", meta = (ClampMin = "0.0", ClampMax = "0.2"))
	float SeabedDepth = 0.07f;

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

	/**
	 * Intersection d'un rayon avec le sol (calculee sur le relief, sans la physique) : sert au point & clic.
	 * Renvoie faux si le rayon ne touche pas le terrain.
	 */
	bool RaycastGround(const FVector& Origin, const FVector& Direction, FVector& OutPoint, float MaxDistance = 200000.f) const;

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
	 * Melange une couleur par cellule (RGB + alpha = intensite) par-dessus la couleur des biomes,
	 * via une texture lue par M_GaiaTerrain. Utilise par l'automate cellulaire pour peindre la biomasse.
	 */
	void ApplyColorOverlay(const TArray<FLinearColor>& Overlay);

	/** Infos lisibles pour le HUD. */
	FString GetDescription() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rendu")
	TObjectPtr<UProceduralMeshComponent> TerrainMesh;

	/** Surface de l'eau : un plan au niveau de la mer, au-dessus des fonds sculptes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gaia|Rendu")
	TObjectPtr<UStaticMeshComponent> WaterSurface;

private:
	int32 Index(int32 X, int32 Y) const { return Y * GeneratedResolution + X; }

	void GenerateHeightAndMoisture(const FGaiaWorldParams& P);
	void SolveBiomes(const FGaiaWorldParams& P);
	void BuildMesh(const FGaiaWorldParams& P);

	/** Biome "ideal" selon altitude/humidite : sert d'a priori pour le WFC. */
	static EGaiaBiome ClassifyBiome(float Height01, float Moisture01, float SeaLevel);

	/** Echantillonnage bilineaire d'une grille de sommets. */
	float SampleBilinear(const TArray<float>& Grid, float GX, float GY) const;

	/** Altitude [0,1] lissee (bicubique) + micro-relief : partagee par le rendu et GetGroundZ (le sol affiche = le sol simule). */
	float SampleGroundHeight01(float GX, float GY) const;

	/** Couleur sRGB d'un sommet affiche : biome, variations, pente rocheuse, rivage, fonds marins. */
	FLinearColor ComputeRenderColor(float GX, float GY, float Height01, const FVector& Normal) const;

	void UpdateWaterSurface(const FGaiaWorldParams& P);
	void SetupTerrainMaterial();
	bool HasWaterSurface() const;

	FGaiaWorldParams ActiveParams;
	int32 GeneratedResolution = 0;
	int32 WFCAttemptsUsed = 0;
	bool bWFCSucceeded = false;

	TArray<float> RawHeights01;		// sortie du bruit fractal normalisee
	TArray<float> FinalHeights01;	// apres aplanissement de l'eau
	TArray<float> Moisture;
	TArray<EGaiaBiome> BiomeGrid;	// grille WFC (BiomeGridResolution^2)
	TArray<EGaiaBiome> VertexBiomes;// biome de chaque sommet

	TArray<float> WaterSmooth;		// masque d'eau floute (rivages doux)
	TArray<float> WaterDepth01;		// profondeur relative sous la mer [0,1]
	FGaiaPerlinNoise DetailNoise{ 1 };
	int32 RenderRes = 0;

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<FLinearColor> BaseColors;
	TArray<FLinearColor> DisplayColors;

	/** Biomasse de la flore peinte via une texture (1 texel = 1 cellule de simulation). */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> OverlayTexture;

	/** Collision du sol en jeu (resolution de simulation), creee a l'execution. */
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> CollisionMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TerrainMID;
};
