// Projet GAIA - Partie 2 : implementation de la plante.
#include "Flora/GaiaPlant.h"

#include "Components/SphereComponent.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Flora/GaiaLSystem.h"
#include "ProceduralMeshComponent.h"

AGaiaPlant::AGaiaPlant()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // la croissance n'a pas besoin d'etre evaluee a chaque image

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	RootComponent = InteractionSphere;
	InteractionSphere->InitSphereRadius(90.f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // cliquable

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
}

void AGaiaPlant::InitPlant(const FGaiaPlantSpecies& InSpecies, int32 InSeed, UMaterialInterface* Material, float InitialGrowth)
{
	Species = InSpecies;
	Growth = FMath::Clamp(InitialGrowth, 0.f, 1.f);

	// Chaque individu a sa propre graine : meme espece, formes differentes.
	FRandomStream Rng(InSeed);
	const FString Word = FGaiaLSystem::Expand(Species, Rng);
	FGaiaMeshData Data;
	FGaiaLSystem::BuildMesh(Word, Species, Rng, Data);

	Mesh->ClearAllMeshSections();
	Mesh->CreateMeshSection_LinearColor(0, Data.Vertices, Data.Triangles, Data.Normals, TArray<FVector2D>(), Data.Colors,
		TArray<FProcMeshTangent>(), false);
	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, -5.f));
	SetActorRotation(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f));

	// La zone d'interaction suit la taille reelle de la plante.
	const FBox Bounds = Mesh->CalcBounds(FTransform::Identity).GetBox();
	InteractionSphere->SetSphereRadius(FMath::Clamp(Bounds.GetExtent().Size2D() * 0.6f, 60.f, 250.f));
	UpdateVisualScale();
}

void AGaiaPlant::BeginPlay()
{
	Super::BeginPlay();
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->RegisterPlant(this);
	}
}

void AGaiaPlant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->UnregisterPlant(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AGaiaPlant::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Growth < 1.f)
	{
		Growth = FMath::Min(1.f, Growth + Species.GrowthRate * GrowthMultiplier * DeltaSeconds);
		UpdateVisualScale();
	}
}

void AGaiaPlant::UpdateVisualScale()
{
	Mesh->SetRelativeScale3D(FVector(FMath::Lerp(MinVisualScale, 1.f, Growth)));
}

float AGaiaPlant::Consume_Implementation(AActor* Eater, float RequestedAmount)
{
	const float Available = Species.Nutrition * Growth;
	const float Taken = FMath::Min(Available, FMath::Max(0.f, RequestedAmount));
	Growth = FMath::Max(0.f, Growth - Taken / FMath::Max(Species.Nutrition, 1.f));
	UpdateVisualScale();
	return Taken;
}

bool AGaiaPlant::IsEdible_Implementation() const
{
	return Growth > 0.15f;
}
