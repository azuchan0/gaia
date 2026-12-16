// Projet GAIA - Gameplay : implementation de la creature du joueur.
#include "Gameplay/GaiaPlayerCreature.h"

#include "Camera/CameraComponent.h"
#include "Core/GaiaEcosystemSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"

AGaiaPlayerCreature::AGaiaPlayerCreature()
{
	AutoPossessAI = EAutoPossessAI::Disabled;
	SpeciesId = TEXT("Joueur");
	DisplayName = FText::FromString(TEXT("Vous"));
	Diet = EGaiaDiet::Omnivore;
	BaseColor = FLinearColor(0.2f, 0.45f, 0.85f);

	// Equilibrage joueur : evolution plus rapide et metabolisme plus doux (accessibilite).
	BaseMaxHealth = 110.f;
	BaseDamage = 11.f;
	BaseSpeed = 480.f;
	XPMultiplier = 1.6f;
	BaseEnergyDrain = 0.5f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->SetUsingAbsoluteRotation(true); // la camera ne tourne pas avec la creature
	CameraBoom->SetUsingAbsoluteScale(true);	// ni ne grandit avec elle
	CameraBoom->TargetArmLength = 1500.f;
	CameraBoom->SetRelativeRotation(FRotator(-58.f, 0.f, 0.f));
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 6.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
}

void AGaiaPlayerCreature::Zoom(float Delta)
{
	CameraBoom->TargetArmLength = FMath::Clamp(CameraBoom->TargetArmLength - Delta * 250.f, MinZoom, MaxZoom);
}

void AGaiaPlayerCreature::HandleLevelUp_Implementation()
{
	// Le joueur choisit : on accumule les niveaux et on propose 3 mutations.
	++PendingLevelUps;
	if (PendingChoices.Num() == 0)
	{
		RollPendingChoices();
	}
}

void AGaiaPlayerCreature::RollPendingChoices()
{
	PendingChoices = RollMutationChoices(3);
	if (PendingChoices.Num() == 0)
	{
		// Plus rien a debloquer : le niveau donne seulement des stats.
		PendingLevelUps = 0;
	}
}

void AGaiaPlayerCreature::ChooseMutation(int32 Index)
{
	if (!PendingChoices.IsValidIndex(Index))
	{
		return;
	}
	const FGaiaMutation Chosen = PendingChoices[Index];
	PendingChoices.Reset();
	PendingLevelUps = FMath::Max(0, PendingLevelUps - 1);
	ApplyMutation(Chosen);
	if (UGaiaEcosystemSubsystem* Eco = GetWorld()->GetSubsystem<UGaiaEcosystemSubsystem>())
	{
		Eco->PushEvent(FString::Printf(TEXT("Votre creature (Nv%d) mute : %s"), Level, *Chosen.DisplayName.ToString()), SpeciesId, 2);
	}
	if (PendingLevelUps > 0)
	{
		RollPendingChoices();
	}
}
