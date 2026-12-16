// Projet GAIA - Contenu par defaut.
#include "Core/GaiaDefaults.h"

#include "Engine/StaticMesh.h"

namespace
{
	FGaiaLSystemRule Rule(const TCHAR* Pred, const TCHAR* Succ, float Prob = 1.f)
	{
		FGaiaLSystemRule R;
		R.Predecessor = Pred;
		R.Successor = Succ;
		R.Probability = Prob;
		return R;
	}

	const TCHAR* SphereMesh = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* ConeMesh = TEXT("/Engine/BasicShapes/Cone.Cone");
	const TCHAR* CubeMesh = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* CylinderMesh = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** Morceau de mesh : Kit = nom dans le kit modulaire, MeshPath = forme du moteur de meme encombrement (repli). */
	FGaiaMutationPart Part(const TCHAR* Kit, const TCHAR* MeshPath, FVector Offset, FVector Scale, FRotator Rot = FRotator::ZeroRotator)
	{
		FGaiaMutationPart P;
		P.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(UGaiaDefaults::KitMeshPath(Kit)));
		P.FallbackMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
		P.Offset = Offset;
		P.Scale = Scale;
		P.Rotation = Rot;
		return P;
	}
}

FString UGaiaDefaults::KitMeshPath(const TCHAR* Name)
{
	return FString::Printf(TEXT("%s/SM_Gaia_%s.SM_Gaia_%s"), CreatureMeshFolder, Name, Name);
}

TArray<FGaiaPlantSpecies> UGaiaDefaults::MakeDefaultPlantSpecies()
{
	TArray<FGaiaPlantSpecies> Out;

	// 1) ARBRE-GAIA : L-system stochastique 3D (ABOP ch.1), ramification en spirale (roulis /).
	{
		FGaiaPlantSpecies S;
		S.Name = TEXT("Arbre-Gaia");
		S.Axiom = TEXT("FFX");
		S.Rules = {
			Rule(TEXT("X"), TEXT("F[&+XL]////[&+XL]////[&+XL]"), 0.6f),
			Rule(TEXT("X"), TEXT("F[&+XL]////[&XL]FX"), 0.4f),
			Rule(TEXT("F"), TEXT("F"), 1.f)
		};
		S.Iterations = 4;
		S.BranchAngle = 28.f;
		S.AngleJitter = 8.f;
		S.SegmentLength = 70.f;
		S.LengthDecay = 0.82f;
		S.BaseRadius = 14.f;
		S.RadiusDecay = 0.62f;
		S.Tropism = 0.15f;
		S.LeafSize = 45.f;
		S.TrunkColor = FLinearColor(0.22f, 0.13f, 0.07f);
		S.LeafColor = FLinearColor(0.12f, 0.5f, 0.12f);
		S.Nutrition = 60.f;
		S.GrowthRate = 0.015f;
		S.PreferredBiomes = { EGaiaBiome::Forest, EGaiaBiome::Grassland };
		S.InitialCount = 30;
		Out.Add(S);
	}

	// 2) CORAIL / ALGUE : ramification dense et courte, recifs et plages.
	{
		FGaiaPlantSpecies S;
		S.Name = TEXT("Corail-Algue");
		S.Axiom = TEXT("F");
		S.Rules = { Rule(TEXT("F"), TEXT("F[+F]F[-F][&FL]"), 0.7f), Rule(TEXT("F"), TEXT("F[^F][-FL]F"), 0.3f) };
		S.Iterations = 3;
		S.BranchAngle = 32.f;
		S.AngleJitter = 10.f;
		S.SegmentLength = 22.f;
		S.LengthDecay = 0.92f;
		S.BaseRadius = 7.f;
		S.RadiusDecay = 0.82f;
		S.Tropism = 0.05f;
		S.LeafSize = 16.f;
		S.TrunkColor = FLinearColor(0.9f, 0.35f, 0.25f);
		S.LeafColor = FLinearColor(1.f, 0.55f, 0.75f);
		S.Nutrition = 25.f;
		S.GrowthRate = 0.03f;
		S.PreferredBiomes = { EGaiaBiome::Reef, EGaiaBiome::Beach };
		S.InitialCount = 22;
		Out.Add(S);
	}

	// 3) MYCELIUM : grappe de champignons ; regle recursive Y pour des pieds de hauteurs variees.
	{
		FGaiaPlantSpecies S;
		S.Name = TEXT("Mycelium");
		S.Axiom = TEXT("X");
		S.Rules = {
			Rule(TEXT("X"), TEXT("F[&&Y]///[&&Y]///[&&Y]///[&&Y]")),
			Rule(TEXT("Y"), TEXT("F^F^FL"), 0.4f),
			Rule(TEXT("Y"), TEXT("F^FFL"), 0.3f),
			Rule(TEXT("Y"), TEXT("F[&Y]^FL"), 0.3f)
		};
		S.Iterations = 4;
		S.BranchAngle = 22.f;
		S.AngleJitter = 6.f;
		S.SegmentLength = 28.f;
		S.LengthDecay = 0.95f;
		S.BaseRadius = 7.f;
		S.RadiusDecay = 0.88f;
		S.Tropism = 0.3f;
		S.LeafSize = 42.f;
		S.TrunkColor = FLinearColor(0.85f, 0.8f, 0.7f);
		S.LeafColor = FLinearColor(0.55f, 0.2f, 0.75f);
		S.Nutrition = 30.f;
		S.GrowthRate = 0.04f;
		S.PreferredBiomes = { EGaiaBiome::Swamp, EGaiaBiome::Forest };
		S.InitialCount = 22;
		Out.Add(S);
	}

	// 4) CACTUS : bras coudes (pitch puis contre-pitch), fleurs jaunes. Survit en zone aride.
	{
		FGaiaPlantSpecies S;
		S.Name = TEXT("Cactus-Epine");
		S.Axiom = TEXT("FFA");
		S.Rules = {
			Rule(TEXT("A"), TEXT("F[&&&&F^^^^FL]//////[&&&&F^^^^FFL]A"), 0.6f),
			Rule(TEXT("A"), TEXT("FFL"), 0.4f)
		};
		S.Iterations = 2;
		S.BranchAngle = 22.f;
		S.AngleJitter = 4.f;
		S.SegmentLength = 50.f;
		S.LengthDecay = 1.f;
		S.BaseRadius = 18.f;
		S.RadiusDecay = 0.72f;
		S.Tropism = 0.3f;
		S.LeafSize = 22.f;
		S.TrunkColor = FLinearColor(0.2f, 0.45f, 0.2f);
		S.LeafColor = FLinearColor(1.f, 0.85f, 0.1f);
		S.Nutrition = 35.f;
		S.GrowthRate = 0.01f;
		S.PreferredBiomes = { EGaiaBiome::Desert, EGaiaBiome::Mountain, EGaiaBiome::Beach };
		S.InitialCount = 18;
		Out.Add(S);
	}

	return Out;
}

TArray<FGaiaMutation> UGaiaDefaults::MakeDefaultMutations()
{
	TArray<FGaiaMutation> Out;
	auto Add = [&Out](FName Id, const TCHAR* Name, const TCHAR* Desc, EGaiaMutationSlot Slot, EGaiaMutationStyle Style,
		EGaiaAbility Ability, int32 MinLevel, FLinearColor Color, TArray<FGaiaMutationPart> Parts) -> FGaiaMutation&
	{
		FGaiaMutation& M = Out.AddDefaulted_GetRef();
		M.Id = Id;
		M.DisplayName = FText::FromString(Name);
		M.Description = FText::FromString(Desc);
		M.Slot = Slot;
		M.Style = Style;
		M.Ability = Ability;
		M.MinLevel = MinLevel;
		M.Color = Color;
		M.Parts = MoveTemp(Parts);
		return M;
	};

	// Code couleur : rouge/orange = offensif, gris/brun = defensif, bleu/violet = mobilite, vert = symbiose.
	const FLinearColor Offensive(0.9f, 0.15f, 0.1f);
	const FLinearColor Defensive(0.45f, 0.38f, 0.3f);
	const FLinearColor Mobility(0.2f, 0.45f, 1.f);
	const FLinearColor Symbiosis(0.15f, 0.85f, 0.25f);

	Add("Horns", TEXT("Cornes"), TEXT("+8 degats"), EGaiaMutationSlot::Head, EGaiaMutationStyle::Offensive, EGaiaAbility::None, 1,
		FLinearColor(0.95f, 0.9f, 0.75f), {
			Part(TEXT("Horn"), ConeMesh, FVector(5, 16, 22), FVector(0.12f, 0.12f, 0.35f), FRotator(-45, 0, 15)),
			Part(TEXT("Horn"), ConeMesh, FVector(5, -16, 22), FVector(0.12f, 0.12f, 0.35f), FRotator(-45, 0, -15)) }).BonusDamage = 8.f;

	Add("Mandibles", TEXT("Mandibules"), TEXT("+5 degats, +10 PV"), EGaiaMutationSlot::Head, EGaiaMutationStyle::Offensive, EGaiaAbility::None, 1,
		Offensive, {
			Part(TEXT("Mandible"), CubeMesh, FVector(30, 10, -10), FVector(0.3f, 0.06f, 0.06f), FRotator(0, -20, 0)),
			Part(TEXT("Mandible"), CubeMesh, FVector(30, -10, -10), FVector(0.3f, 0.06f, 0.06f), FRotator(0, 20, 0)) });
	Out.Last().BonusDamage = 5.f;
	Out.Last().BonusMaxHealth = 10.f;

	Add("Venom", TEXT("Glandes a venin"), TEXT("Les morsures empoisonnent (degats sur 5 s)"), EGaiaMutationSlot::Head, EGaiaMutationStyle::Offensive, EGaiaAbility::Venom, 3,
		FLinearColor(0.5f, 1.f, 0.1f), {
			Part(TEXT("Gland"), SphereMesh, FVector(5, 20, 0), FVector(0.16f)),
			Part(TEXT("Gland"), SphereMesh, FVector(5, -20, 0), FVector(0.16f)) }).BonusDamage = 2.f;

	Add("TailClub", TEXT("Queue massue"), TEXT("+6 degats"), EGaiaMutationSlot::Tail, EGaiaMutationStyle::Offensive, EGaiaAbility::None, 2,
		FLinearColor(0.35f, 0.35f, 0.4f), {
			Part(TEXT("TailSegment"), CylinderMesh, FVector(-20, 0, 0), FVector(0.1f, 0.1f, 0.5f), FRotator(90, 0, 0)),
			Part(TEXT("Club"), SphereMesh, FVector(-50, 0, 0), FVector(0.32f)) }).BonusDamage = 6.f;

	Add("Spikes", TEXT("Epines dorsales"), TEXT("Renvoie 30% des degats de melee, +5% armure"), EGaiaMutationSlot::Back, EGaiaMutationStyle::Defensive, EGaiaAbility::Spikes, 2,
		FLinearColor(1.f, 0.45f, 0.05f), {
			Part(TEXT("Spike"), ConeMesh, FVector(-25, 0, -5), FVector(0.14f, 0.14f, 0.35f)),
			Part(TEXT("Spike"), ConeMesh, FVector(0, 0, 0), FVector(0.16f, 0.16f, 0.42f)),
			Part(TEXT("Spike"), ConeMesh, FVector(25, 0, -5), FVector(0.14f, 0.14f, 0.35f)) }).BonusArmor = 0.05f;

	{
		FGaiaMutation& M = Add("Carapace", TEXT("Carapace"), TEXT("+25% armure, +30 PV, -40 vitesse"), EGaiaMutationSlot::Back, EGaiaMutationStyle::Defensive, EGaiaAbility::None, 1,
			Defensive, { Part(TEXT("Shell"), SphereMesh, FVector(0, 0, -12), FVector(0.95f, 0.8f, 0.35f)) });
		M.BonusArmor = 0.25f; M.BonusMaxHealth = 30.f; M.BonusSpeed = -40.f;
	}

	Add("Wings", TEXT("Ailes vestigiales"), TEXT("Sprint : +80 vitesse"), EGaiaMutationSlot::Back, EGaiaMutationStyle::Mobility, EGaiaAbility::Sprint, 2,
		FLinearColor(0.6f, 0.3f, 1.f), {
			Part(TEXT("Wing"), CubeMesh, FVector(0, 45, 0), FVector(0.4f, 0.5f, 0.03f), FRotator(0, 0, 20)),
			Part(TEXT("Wing"), CubeMesh, FVector(0, -45, 0), FVector(0.4f, 0.5f, 0.03f), FRotator(0, 0, -20)) }).BonusSpeed = 80.f;

	Add("LongLegs", TEXT("Longues pattes"), TEXT("+150 vitesse"), EGaiaMutationSlot::Legs, EGaiaMutationStyle::Mobility, EGaiaAbility::None, 1,
		Mobility, {
			Part(TEXT("Leg"), CylinderMesh, FVector(30, 28, 0), FVector(0.08f, 0.08f, 0.55f)),
			Part(TEXT("Leg"), CylinderMesh, FVector(30, -28, 0), FVector(0.08f, 0.08f, 0.55f)),
			Part(TEXT("Leg"), CylinderMesh, FVector(-30, 28, 0), FVector(0.08f, 0.08f, 0.55f)),
			Part(TEXT("Leg"), CylinderMesh, FVector(-30, -28, 0), FVector(0.08f, 0.08f, 0.55f)) }).BonusSpeed = 150.f;

	Add("Fins", TEXT("Nageoires"), TEXT("Peut traverser l'eau, +40 vitesse"), EGaiaMutationSlot::Tail, EGaiaMutationStyle::Mobility, EGaiaAbility::Swim, 1,
		FLinearColor(0.1f, 0.7f, 1.f), {
			Part(TEXT("FinDorsal"), CubeMesh, FVector(-15, 0, 5), FVector(0.45f, 0.04f, 0.4f)),
			Part(TEXT("Fin"), CubeMesh, FVector(25, 40, -20), FVector(0.3f, 0.25f, 0.03f), FRotator(0, 20, 0)),
			Part(TEXT("Fin"), CubeMesh, FVector(25, -40, -20), FVector(0.3f, 0.25f, 0.03f), FRotator(0, -20, 0)) }).BonusSpeed = 40.f;

	{
		FGaiaMutation& M = Add("SymbioticMoss", TEXT("Mousse symbiotique"), TEXT("Symbiose (Margulis) : energie au repos sur la biomasse, +2 PV/s"), EGaiaMutationSlot::Body, EGaiaMutationStyle::Symbiosis, EGaiaAbility::Photosynthesis, 1,
			Symbiosis, {
				Part(TEXT("Moss"), SphereMesh, FVector(10, 0, 25), FVector(0.55f, 0.45f, 0.2f)),
				Part(TEXT("Moss"), SphereMesh, FVector(-20, 15, 20), FVector(0.4f, 0.3f, 0.18f)),
				Part(TEXT("Moss"), SphereMesh, FVector(-15, -18, 18), FVector(0.35f, 0.3f, 0.15f)) });
		M.BonusRegen = 2.f;
	}

	{
		FGaiaMutation& M = Add("Bulk", TEXT("Masse corporelle"), TEXT("+60 PV, -50 vitesse"), EGaiaMutationSlot::Body, EGaiaMutationStyle::Defensive, EGaiaAbility::None, 3,
			FLinearColor(0.3f, 0.2f, 0.25f), { Part(TEXT("Body"), SphereMesh, FVector(-5, 0, 5), FVector(1.25f, 0.95f, 0.85f)) });
		M.BonusMaxHealth = 60.f; M.BonusSpeed = -50.f;
	}

	Add("Camouflage", TEXT("Camouflage lichen"), TEXT("Detecte 2x plus tard par les predateurs"), EGaiaMutationSlot::Body, EGaiaMutationStyle::Symbiosis, EGaiaAbility::Camouflage, 2,
		FLinearColor(0.35f, 0.42f, 0.2f), {
			Part(TEXT("Lichen"), CubeMesh, FVector(15, 20, 15), FVector(0.25f, 0.2f, 0.08f), FRotator(10, 20, 30)),
			Part(TEXT("Lichen"), CubeMesh, FVector(-15, -20, 18), FVector(0.25f, 0.2f, 0.08f), FRotator(-10, 50, -30)),
			Part(TEXT("Lichen"), CubeMesh, FVector(-25, 10, 25), FVector(0.2f, 0.2f, 0.08f), FRotator(5, 80, 10)) }).BonusRegen = 0.5f;

	return Out;
}
