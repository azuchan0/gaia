// Projet GAIA - Partie 2 : L-system parametrique stochastique et interpretation "tortue 3D".
#pragma once

#include "CoreMinimal.h"
#include "Core/GaiaTypes.h"

/** Geometrie produite par l'interpretation d'un L-system (directement injectable dans un ProceduralMesh). */
struct PROJGAIA_API FGaiaMeshData
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FLinearColor> Colors;

	/** Ajoute un triangle en garantissant que sa face visible regarde dans la direction OutwardHint. */
	void AddTriangle(int32 A, int32 B, int32 C, const FVector& OutwardHint);
	void Reset();
};

/**
 * L-system (Prusinkiewicz & Lindenmayer, "The Algorithmic Beauty of Plants").
 *
 * Alphabet interprete par la tortue :
 *   F  avance et trace un segment          f  avance sans tracer
 *   +  lacet gauche   -  lacet droite      &  tangage bas   ^  tangage haut
 *   \  roulis gauche  /  roulis droite     |  demi-tour
 *   [  empile l'etat  ]  depile l'etat     L  feuille / fleur / chapeau
 * Tout autre symbole (X, Y, A...) ne sert qu'a la reecriture.
 *
 * "Parametrique" : la longueur et le rayon decroissent avec la profondeur de branche
 * (LengthDecay / RadiusDecay), l'angle est perturbe (AngleJitter) et un tropisme courbe les segments.
 */
class PROJGAIA_API FGaiaLSystem
{
public:
	/** Applique Iterations reecritures a l'axiome (regles stochastiques ponderees). */
	static FString Expand(const FGaiaPlantSpecies& Species, FRandomStream& Rng, int32 MaxLength = 30000);

	/** Interprete la chaine avec une tortue 3D et construit cylindres (branches) + octaedres (feuilles). */
	static void BuildMesh(const FString& Word, const FGaiaPlantSpecies& Species, FRandomStream& Rng, FGaiaMeshData& Out,
		int32 CylinderSides = 6);
};
